import argparse
import csv
import glob
import json
import os
import re
import statistics
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from tests.core.uart_client import ClientUART, ProtocolStatus  # noqa: E402

T3_DIR = Path(__file__).resolve().parent.parent
BENCH_PC_DIR = T3_DIR / "bench_pc"
RESULTS_DIR = T3_DIR / "results"
ARM_BIN_DIR = Path.home() / ".local" / "opt" / "arm-none-eabi" / "bin"


def detect_serial_port() -> str:
    env_port = os.environ.get("STM32_PORT")
    if env_port:
        return env_port
    if os.path.exists("/dev/ttyACM0"):
        return "/dev/ttyACM0"
    mac_ports = sorted(glob.glob("/dev/cu.usbmodem*"))
    if mac_ports:
        return mac_ports[0]
    raise RuntimeError("Porta serial STM32 nao encontrada.")


def generate_prng_input(seed: int, n: int) -> list[int]:
    state = seed & 0xFFFFFFFF
    values: list[int] = []
    for _ in range(n):
        state = (state * 1664525 + 1013904223) & 0xFFFFFFFF
        u16 = (state >> 16) & 0xFFFF
        values.append(u16 - 0x10000 if u16 >= 0x8000 else u16)
    return values


def fnv1a_i16(values: list[int]) -> str:
    h = 2166136261
    for v in values:
        u = v & 0xFFFF
        h = ((h ^ (u & 0xFF)) * 16777619) & 0xFFFFFFFF
        h = ((h ^ ((u >> 8) & 0xFF)) * 16777619) & 0xFFFFFFFF
    return f"0x{h:08x}"


def run_cmd(cmd: list[str], cwd: Path, env: dict[str, str] | None = None) -> str:
    merged_env = os.environ.copy()
    merged_env["PATH"] = f"{ARM_BIN_DIR}:/opt/homebrew/bin:{merged_env.get('PATH', '')}"
    if env:
        merged_env.update(env)
    proc = subprocess.run(cmd, cwd=cwd, env=merged_env, text=True, capture_output=True, check=True)
    return proc.stdout


def parse_arm_size(elf_path: Path, heap_obj_path: Path) -> dict:
    berkeley_out = run_cmd(["arm-none-eabi-size", str(elf_path), str(heap_obj_path)], T3_DIR)
    lines = [ln.strip() for ln in berkeley_out.strip().splitlines() if ln.strip()]
    elf_vals = lines[1].split()
    obj_vals = lines[2].split()

    sysv_out = run_cmd(["arm-none-eabi-size", "-A", str(elf_path)], T3_DIR)
    sections: dict[str, int] = {}
    for ln in sysv_out.splitlines():
        parts = ln.split()
        if len(parts) >= 2 and parts[0].startswith("."):
            try:
                sections[parts[0]] = int(parts[1])
            except ValueError:
                pass

    nm_out = run_cmd(["arm-none-eabi-nm", "-S", str(elf_path)], T3_DIR)
    heap_symbol_bytes = 0
    for ln in nm_out.splitlines():
        parts = ln.split()
        if len(parts) >= 4 and parts[3] == "heap":
            heap_symbol_bytes = int(parts[1], 16)
            break

    return {
        "app_text": int(elf_vals[0]),
        "app_data": int(elf_vals[1]),
        "app_bss": int(elf_vals[2]),
        "sections": {
            "isr_vector": sections.get(".isr_vector", 0),
            "text": sections.get(".text", 0),
            "rodata": sections.get(".rodata", 0),
            "data": sections.get(".data", 0),
            "bss": sections.get(".bss", 0),
            "user_heap_stack": sections.get("._user_heap_stack", 0),
        },
        "heap_obj_text": int(obj_vals[0]),
        "heap_obj_data": int(obj_vals[1]),
        "heap_obj_bss": int(obj_vals[2]),
        "heap_struct_bytes": heap_symbol_bytes,
    }


def parse_macos_size(bin_path: Path, obj_path: Path) -> dict:
    bin_out = run_cmd(["size", "-m", str(bin_path)], BENCH_PC_DIR)
    obj_out = run_cmd(["size", "-m", str(obj_path)], BENCH_PC_DIR)

    def extract(pattern: str, text: str) -> int:
        m = re.search(pattern, text)
        return int(m.group(1)) if m else 0

    return {
        "app_text_section": extract(r"Section __text:\s+(\d+)", bin_out),
        "app_text_segment_total": extract(r"Segment __TEXT:.*?\n(?:.*?\n)*?\ttotal\s+(\d+)", bin_out),
        "app_cstring": extract(r"Section __cstring:\s+(\d+)", bin_out),
        "app_data_got": extract(r"Section __got:\s+(\d+)", bin_out),
        "app_bss": extract(r"Section __bss:\s+(\d+)", bin_out),
        "heap_obj_text": extract(r"Section \(__TEXT, __text\):\s+(\d+)", obj_out),
    }


def summarize(values: list[float]) -> dict[str, float]:
    return {
        "n_runs": len(values),
        "mean_us": round(statistics.mean(values), 3),
        "stdev_us": round(statistics.stdev(values), 3) if len(values) > 1 else 0.0,
        "min_us": round(min(values), 3),
        "max_us": round(max(values), 3),
    }


def run_pc_bench(n: int, runs: int, mode: str) -> list[dict]:
    out = run_cmd([str(BENCH_PC_DIR / "build" / "bench_pc"), str(n), str(runs), mode], BENCH_PC_DIR)
    rows = []
    for row in csv.DictReader(out.splitlines()):
        rows.append(
            {
                "run": int(row["run"]),
                "seed": int(row["seed"]),
                "elapsed_ns": int(row["elapsed_ns"]),
                "elapsed_us": float(row["elapsed_us"]),
                "result_hash": row["result_hash"],
            }
        )
    return rows


def run_stm32_bench(client: ClientUART, n: int, runs: int, mode: str, expected_hashes: list[str]) -> list[dict]:
    rows = []
    for r in range(runs):
        seed = 42 if mode == "fixed" else (r + 1)
        values = generate_prng_input(seed, n)

        client.clear()
        for v in values:
            status = client.push(v)
            if status != ProtocolStatus.STATUS_OK:
                raise RuntimeError(f"STM32 push failed on run {r + 1}, seed {seed}: {status}")

        popped: list[int] = []
        for _ in range(n):
            status, val = client.pop()
            if status != ProtocolStatus.STATUS_OK or val is None:
                raise RuntimeError(f"STM32 pop failed on run {r + 1}, seed {seed}: {status}")
            popped.append(val)

        total_cycles, op_count, sysclk_hz = client.get_stats()
        if op_count != 2 * n:
            raise RuntimeError(f"Unexpected op_count={op_count} (expected {2 * n})")

        for i in range(1, len(popped)):
            if popped[i] > popped[i - 1]:
                raise RuntimeError(f"STM32 output not descending on run {r + 1} at {i}")

        actual_hash = fnv1a_i16(popped)
        if actual_hash != expected_hashes[r]:
            raise RuntimeError(
                f"Hash mismatch on run {r + 1} (seed={seed}): STM32={actual_hash} != PC={expected_hashes[r]}"
            )

        elapsed_us = (total_cycles / sysclk_hz) * 1_000_000.0
        rows.append(
            {
                "run": r + 1,
                "seed": seed,
                "cycles": total_cycles,
                "sysclk_hz": sysclk_hz,
                "elapsed_us": round(elapsed_us, 3),
                "result_hash": actual_hash,
            }
        )
        if (r + 1) % 5 == 0 or r == 0 or (r + 1) == runs:
            print(
                f"    [{mode}] STM32 run {r + 1}/{runs} (seed={seed}): {elapsed_us:.3f} us ({total_cycles} cycles)",
                flush=True,
            )
    return rows


def main() -> None:
    parser = argparse.ArgumentParser(description="Benchmark comparativo PC vs STM32 (Atividade 1a - T3)")
    parser.add_argument("--n", type=int, default=1000, help="Quantidade de elementos int16_t por execucao")
    parser.add_argument("--multi-runs", type=int, default=30, help="Numero de entradas distintas (seeds 1..K)")
    parser.add_argument("--fixed-runs", type=int, default=10, help="Numero de repeticoes da seed fixa (42)")
    parser.add_argument("--opts", default="-O0,-O2", help="Niveis de otimizacao separados por virgula")
    parser.add_argument("--output-prefix", default="baseline_t3", help="Prefixo dos arquivos em results/")
    parser.add_argument("--label", default="Baseline (Binary Heap)", help="Rotulo do conjunto medido")
    args = parser.parse_args()
    opts_list = [o.strip() for o in args.opts.split(",") if o.strip()]

    make_flags: list[str] = []
    if not (T3_DIR / "Makefile").exists() and (T3_DIR / "Makefile.cli").exists():
        make_flags = ["-f", "Makefile.cli"]

    RESULTS_DIR.mkdir(parents=True, exist_ok=True)
    port = detect_serial_port()
    print(f"Porta serial STM32: {port}", flush=True)

    all_results: dict = {
        "label": args.label,
        "n_elements": args.n,
        "multi_runs": args.multi_runs,
        "fixed_runs": args.fixed_runs,
        "serial_port": port,
        "optimizations": {},
    }

    for opt in opts_list:
        print(f"\n=== Medindo nivel de otimizacao {opt} ({args.label}) ===", flush=True)
        run_cmd(["make", "-C", str(BENCH_PC_DIR), "clean"], T3_DIR)
        run_cmd(["make", "-C", str(BENCH_PC_DIR), f"OPT={opt}"], T3_DIR)
        pc_mem = parse_macos_size(BENCH_PC_DIR / "build" / "bench_pc", BENCH_PC_DIR / "build" / "heap.o")

        run_cmd(["make", *make_flags, "clean"], T3_DIR)
        run_cmd(["make", *make_flags, f"OPT={opt}"], T3_DIR)
        run_cmd(["make", *make_flags, "flash"], T3_DIR)
        stm32_mem = parse_arm_size(T3_DIR / "build" / "t3.elf", T3_DIR / "build" / "Src" / "heap.o")

        pc_multi = run_pc_bench(args.n, args.multi_runs, "multi")
        pc_fixed = run_pc_bench(args.n, args.fixed_runs, "fixed")

        client = ClientUART(port, timeout=3.0, verbose=False)
        try:
            stm32_multi = run_stm32_bench(
                client, args.n, args.multi_runs, "multi", [r["result_hash"] for r in pc_multi]
            )
            stm32_fixed = run_stm32_bench(
                client, args.n, args.fixed_runs, "fixed", [r["result_hash"] for r in pc_fixed]
            )
        finally:
            client.clear()
            client.serial.close()

        pc_multi_sum = summarize([r["elapsed_us"] for r in pc_multi])
        stm32_multi_sum = summarize([r["elapsed_us"] for r in stm32_multi])
        pc_fixed_sum = summarize([r["elapsed_us"] for r in pc_fixed])
        stm32_fixed_sum = summarize([r["elapsed_us"] for r in stm32_fixed])

        all_results["optimizations"][opt] = {
            "memory": {
                "pc": pc_mem,
                "stm32": stm32_mem,
            },
            "timing_multi": {
                "pc_summary": pc_multi_sum,
                "stm32_summary": stm32_multi_sum,
                "stm32_cycles_mean": round(statistics.mean(r["cycles"] for r in stm32_multi), 2),
                "pc_runs": pc_multi,
                "stm32_runs": stm32_multi,
            },
            "timing_fixed": {
                "pc_summary": pc_fixed_sum,
                "stm32_summary": stm32_fixed_sum,
                "stm32_cycles_mean": round(statistics.mean(r["cycles"] for r in stm32_fixed), 2),
                "pc_runs": pc_fixed,
                "stm32_runs": stm32_fixed,
            },
        }
        print(
            f"  Resumo {opt} (multi N={args.n}): PC={pc_multi_sum['mean_us']} +/- {pc_multi_sum['stdev_us']} us | "
            f"STM32={stm32_multi_sum['mean_us']} +/- {stm32_multi_sum['stdev_us']} us",
            flush=True,
        )

    json_path = RESULTS_DIR / f"{args.output_prefix}.json"
    json_path.write_text(json.dumps(all_results, indent=2), encoding="utf-8")

    md_lines = [
        f"# {args.label} — Atividade T3 (N = {args.n} `int16_t`)\n",
        f"- **Entradas distintas (`multi`):** {args.multi_runs} seeds (`1..{args.multi_runs}`)\n",
        f"- **Entradas repetidas (`fixed`):** {args.fixed_runs} execuções com `seed = 42`\n",
        "- **Validação:** 100% dos hashes FNV-1a conferidos entre PC e STM32.\n",
    ]

    for opt, data in all_results["optimizations"].items():
        pc_m = data["memory"]["pc"]
        st_m = data["memory"]["stm32"]
        tm = data["timing_multi"]
        tf = data["timing_fixed"]
        md_lines.extend(
            [
                f"\n## Otimização `{opt}`\n",
                "### Tempo de computação (apenas `heap_inserir` + `heap_remover_maximo`)\n",
                "| Cenário | Plataforma | Média (µs) | Desvio Padrão (µs) | Mín (µs) | Máx (µs) | Ciclos Médios |\n",
                "| --- | --- | ---: | ---: | ---: | ---: | ---: |\n",
                f"| {args.multi_runs} entradas (`multi`) | PC | {tm['pc_summary']['mean_us']:.3f} | {tm['pc_summary']['stdev_us']:.3f} | {tm['pc_summary']['min_us']:.3f} | {tm['pc_summary']['max_us']:.3f} | — |\n",
                f"| {args.multi_runs} entradas (`multi`) | STM32 (48 MHz) | {tm['stm32_summary']['mean_us']:.3f} | {tm['stm32_summary']['stdev_us']:.3f} | {tm['stm32_summary']['min_us']:.3f} | {tm['stm32_summary']['max_us']:.3f} | {tm['stm32_cycles_mean']:.0f} |\n",
                f"| {args.fixed_runs} repetições (`fixed`) | PC | {tf['pc_summary']['mean_us']:.3f} | {tf['pc_summary']['stdev_us']:.3f} | {tf['pc_summary']['min_us']:.3f} | {tf['pc_summary']['max_us']:.3f} | — |\n",
                f"| {args.fixed_runs} repetições (`fixed`) | STM32 (48 MHz) | {tf['stm32_summary']['mean_us']:.3f} | {tf['stm32_summary']['stdev_us']:.3f} | {tf['stm32_summary']['min_us']:.3f} | {tf['stm32_summary']['max_us']:.3f} | {tf['stm32_cycles_mean']:.0f} |\n",
                "\n### Memória de código e dados\n",
                "| Métrica | PC (macOS arm64) | STM32F030R8 (Cortex-M0) |\n",
                "| --- | ---: | ---: |\n",
                f"| Algoritmo isolado (`heap.o` `__text`/`.text`) | {pc_m['heap_obj_text']} B | {st_m['heap_obj_text']} B |\n",
                f"| Código da aplicação (`__text` / `.text`+`.isr`+`.rodata`) | {pc_m['app_text_section']} B (seg `__TEXT`: {pc_m['app_text_segment_total']} B) | {st_m['app_text']} B |\n",
                f"| Dados inicializados (`.data` / `__got`) | {pc_m['app_data_got']} B | {st_m['app_data']} B |\n",
                f"| Dados não-inicializados (`.bss` / `__bss`) | {pc_m['app_bss']} B | {st_m['sections']['bss']} B (`heap`: {st_m['heap_struct_bytes']} B; + `heap/stack`: {st_m['sections']['user_heap_stack']} B) |\n",
            ]
        )

    md_path = RESULTS_DIR / f"{args.output_prefix}.md"
    md_path.write_text("".join(md_lines), encoding="utf-8")
    print(f"\nSalvo em {json_path} e {md_path}", flush=True)


if __name__ == "__main__":
    main()
