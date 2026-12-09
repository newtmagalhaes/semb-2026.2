# Relatório Comparativo T3 — Baseline vs Otimizado (PC e STM32)

- **Plataforma embarcada:** NUCLEO-F030R8 (`STM32F030R8Tx`, ARM Cortex-M0 @ 48 MHz, 64 KB Flash, 8 KB SRAM)
- **Plataforma PC:** macOS Apple Silicon (`arm64`)
- **Condições idênticas de teste:** $N = 1000$ elementos `int16_t` por execução:
  - `multi`: 30 vetores distintos (`seed = 1..30` via PRNG LCG determinístico)
  - `fixed`: 10 repetições do mesmo vetor (`seed = 42`)
  - **Conferência:** 100% dos hashes FNV-1a idênticos entre PC e STM32 em todas as versões

---

## 1. Resumo dos Experimentos de Otimização (Atividade 2)

O parâmetro escolhido para otimização na Atividade 2 foi **TEMPO de computação** no núcleo algorítmico (`Inc/heap.h` e `Src/heap.c`), mantendo exatamente a mesma assinatura de API e os mesmos **6.004 bytes** de `Heap` na SRAM.

Durante a investigação empírica no STM32F030R8 (`-O2`, probe de 3 seeds), testamos três variantes:

| Estratégia testada em `heap.c` | PC `-O2` (µs) | STM32 `-O2` (µs) | Ciclos STM32 `-O2` | Resultado no STM32 vs Baseline |
| --- | ---: | ---: | ---: | --- |
| **Baseline:** Binary Max-Heap top-down | 38.264 | 8526.219 | 409.258 | Referência |
| **Candidato 1:** Binary Max-Heap + Floyd bottom-up | 45.972 | 9156.688 | 439.521 | -7,4% mais lento |
| **Candidato 2:** 4-ary Max-Heap + Floyd bottom-up (leitura simultânea) | 22.389 | 9282.632 | 445.566 | -8,9% mais lento |
| **Escolhida:** 4-ary Top-Down + chaves XOR `0x8000` + `tamanho` no offset 0 | 47.925 | **7409.245** | **355.644** | **+13,10% mais rápido (1,15×)** |

### Por que isso aconteceu no Cortex-M0 (análise arquitetural)?
1. **Por que Floyd bottom-up piorou em uma Max-Heap:** na remoção (`heap_remover_maximo`), o elemento `ultimo` vem de uma folha (logo tende a ser pequeno). O método de Floyd desce o buraco sempre até uma folha e **depois** executa uma segunda subida (`while (buraco > 0)`), fazendo leituras/escritas extras em comparação ao top-down padrão.
2. **Por que a 4-ária ingênua ganhou no PC (1,71×) mas perdeu no STM32 (-8,9%):** o PC Apple Silicon (`arm64`) tem 32 registradores de uso geral e execução *out-of-order*, comportando os 4 filhos simultâneos em registradores. Já o **Cortex-M0 (ARMv6-M)** possui apenas **8 registradores baixos (`r0–r7`)** para operações aritméticas: carregar `v0..v3` juntos gerou *register spilling* massivo (`r8–r11` + pilha), anulando o ganho da menor altura ($\log_4 n$ vs $\log_2 n$).
3. **Por que a versão escolhida venceu no STM32 (-13,10% / -53.614 ciclos):**
   - **Árvore 4-ária (`d = 4`) top-down** sem fase de retorno de Floyd: reduz a altura de $\approx 10$ para $\approx 5$ níveis e substitui `/ 2` por `>> 2` e `<< 2`.
   - **Varredura sequencial dos 4 filhos contíguos (`p[0..3]`):** mantém apenas `best`, `bi` e `v` ativos, evitando *spills* de pilha no Cortex-M0.
   - **Mapeamento preservador de ordem (`uint16_t` via `valor ^ 0x8000`):** transforma `int16_t` em `uint16_t`, permitindo ao Cortex-M0 usar `LDRH [r7, #2/#4/#6]` com *offset* imediato em vez de `LDRSH` (que no ARMv6-M só aceita endereçamento por registrador).
   - **`tamanho` no offset `0` da `struct Heap`:** permite `LDR [r0, #0]` direto sem carregar o deslocamento `0x1770` do *literal pool*.

---

## 2. Comparativo Completo: Baseline vs Otimizado (`-O2` e `-O0`)

### 2.1 Tempo de Computação (apenas `heap_inserir` + `heap_remover_maximo`, $N = 1000$)

| Otimização | Cenário | Plataforma | Baseline Média ± DP (µs) | Otimizado Média ± DP (µs) | Ciclos (Base → Otim.) | Ganho (Speedup / Redução) |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| `-O2` | `multi` (30 seeds) | **STM32** (48 MHz) | 8526.219 ± 18.560 | **7409.245 ± 15.630** | 409.258 → **355.644** | **1,15× (-13,10%)** |
| `-O2` | `fixed` (10× seed 42) | **STM32** (48 MHz) | 8524.573 ± 3.080 | **7413.365 ± 3.206** | 409.180 → **355.842** | **1,15× (-13,04%)** |
| `-O2` | `multi` (30 seeds) | **PC** (arm64) | 38.264 ± 2.212 | 47.925 ± 1.481 | — | 0,80× (+25,25%)* |
| `-O2` | `fixed` (10× seed 42) | **PC** (arm64) | 24.659 ± 3.577 | 23.817 ± 3.177 | — | 1,04× (-3,41%) |
| `-O0` | `multi` (30 seeds) | **STM32** (48 MHz) | 19678.165 ± 43.611 | **18690.008 ± 43.485** | 944.552 → **897.120** | **1,05× (-5,02%)** |
| `-O0` | `fixed` (10× seed 42) | **STM32** (48 MHz) | 19673.427 ± 5.684 | **18703.585 ± 5.642** | 944.324 → **897.772** | **1,05× (-4,93%)** |
| `-O0` | `multi` (30 seeds) | **PC** (arm64) | 122.345 ± 5.059 | 58.453 ± 1.138 | — | 2,09× (-52,22%) |

*\*Nota: no PC `arm64` `-O2`, a varredura sequencial com dependência de dados em `best`/`bi` limita o paralelismo out-of-order (enquanto a versão com leitura paralela de 4 filhos chegou a `22.389 µs` no PC); já no Cortex-M0 embarcado, que é o alvo da Atividade 2, a varredura sequencial foi indispensável para eliminar spills e atingir o ganho de 13,10%.*

### 2.2 Memória de Código e Dados

| Métrica | `-O0` Baseline STM32 | `-O0` Otimizado STM32 | `-O2` Baseline STM32 | `-O2` Otimizado STM32 | `-O2` Baseline PC | `-O2` Otimizado PC |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| **Código do algoritmo (`heap.o`)** | 404 B | 676 B (+272 B) | 208 B | 292 B (+84 B) | 280 B | 440 B (+160 B) |
| **Código da aplicação** (`text` Flash / `__text` PC) | 11.232 B | 11.472 B (+240 B) | 7.252 B | 7.336 B (+84 B) | 1.072 B | 1.232 B (+160 B) |
| **Dados inicializados (`.data` / `__got`)** | 12 B | 12 B (0 B) | 12 B | 12 B (0 B) | 56 B | 56 B (0 B) |
| **Dados `.bss` (`heap` = 6.004 B no STM32)** | 6.192 B | 6.192 B (0 B) | 6.192 B | 6.192 B (0 B) | 18.008 B | 18.008 B (0 B) |
| **Reserva stack+heap linker (`._user_heap_stack`)** | 1.536 B | 1.536 B (0 B) | 1.536 B | 1.536 B (0 B) | — | — |

---

## 3. Validação no Osciloscópio (Tektronix MSO 4034B) e Energia (Atividade 1b)

Para validar externamente o tempo medido pelo `TIM3` e medir a corrente em execução contínua, foram gravados firmwares dedicados (`osc_baseline` e `osc_otimizado`) executando em loop a mesma entrada (`N = 1000`, `seed = 42`, `-O2`), com o pino **`D13` (`PA5` / `LD2`)** em nível alto durante o algoritmo e pausa de **`20 ms`** em nível baixo entre execuções.

### 3.1 Capturas no Osciloscópio (`D13` / `PA5` e `CH1` Corrente)

| Versão (`-O2`, `N = 1000`, `seed = 42`) | Captura |
| --- | --- |
| **Baseline** (`Binary Heap`) | ![Osciloscopio Baseline](images/osc_baseline.jpg) |
| **Otimizado** (`4-ary Top-Down XOR`) | ![Osciloscopio Otimizado](images/osc_otimizado.jpg) |

### 3.2 Coerência Osciloscópio × `TIM3` (`-O2`, `N = 1000`, `seed = 42`)

| Método de medição | Baseline (Binary) | Otimizado (4-ary XOR) | Redução / Speedup |
| --- | ---: | ---: | ---: |
| **Osciloscópio (`D13`/`PA5`, algoritmo puro)** | ~`7,80 ms` (`-Width` pausa = `20,15 ms`) | **`6,800 ms`** (cursores `a`–`b` @ `1,00 ms/div`) | **-1,00 ms (-12,8% / 1,15×)** |
| **`TIM3` interno (48 MHz, 2.000 chamadas via UART)** | `8,525 ms` (`409.180` ciclos) | **`7,413 ms`** (`355.842` ciclos) | **-1,11 ms (-13,0% / 1,15×)** |

- **Por que `TIM3` dá ~`0,6–0,7 ms` acima do osciloscópio nos dois casos?** No protocolo UART, `bench_timer_start()` / `bench_timer_stop_and_accumulate()` envolvem individualmente cada uma das 2.000 operações (`CMD_PUSH`/`CMD_POP`), somando esse pequeno overhead fixo de chamada; no osciloscópio, `PA5` sobe uma única vez antes das 1.000 inserções e desce após as 1.000 remoções. O **ganho relativo (1,15× / ~13%) é praticamente idêntico nos dois métodos**.
- **Papel do delay de `20 ms`:** na primeira captura (`4,00 ms/div`), a medição `-Width = 20,15 ms` confirma exatamente o `HAL_Delay(20u)` em nível baixo, distinguindo sem ambiguidade a pausa de sincronismo do pulso alto do algoritmo (~`1,95 div × 4,00 ms/div ≈ 7,80 ms`).

### 3.3 Potência e Energia ($P = V \cdot I$, $E = P \cdot t$)

Nas capturas do osciloscópio, o canal `CH1` registrou corrente média de **`64,80 ± 0,48 mA`** no Baseline e **`66,21 ± 0,43 mA`** no Otimizado. Essa faixa (~`65 mA`) é característica da alimentação total da placa NUCLEO via **USB (`5,0 V`)** — que inclui ST-Link V2-1, regulador LDO e LEDs além do MCU *(o STM32F030R8 isolado em `JP6` a `3,3 V` consome ~12–20 mA)*. Abaixo estão os cálculos para ambos os referenciais de tensão possíveis:

| Referência de Tensão ($V$) | Versão (`-O2`, `seed = 42`) | $I_{\text{médio}}$ (mA) | $P = V \cdot I$ (mW) | $t_{\text{osc}}$ (ms) | $E_{\text{osc}} = P \cdot t_{\text{osc}}$ (mJ) | $t_{\text{TIM3}}$ (ms) | $E_{\text{TIM3}} = P \cdot t_{\text{TIM3}}$ (mJ) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| **`5,00 V` (USB — placa completa)** | **Baseline** | `64,80` | `324,0` | `7,80` | **`2,527`** | `8,525` | **`2,762`** |
| **`5,00 V` (USB — placa completa)** | **Otimizado** | `66,21` | `331,1` | `6,80` | **`2,251` (-10,9%)** | `7,413` | **`2,454` (-11,2%)** |
| **`3,27 V` (linha `VDD` medida via ST-Link)** | **Baseline** | `64,80` | `211,9` | `7,80` | **`1,653`** | `8,525` | **`1,806`** |
| **`3,27 V` (linha `VDD` medida via ST-Link)** | **Otimizado** | `66,21` | `216,5` | `6,80` | **`1,472` (-10,9%)** | `7,413` | **`1,605` (-11,2%)** |

#### Por que `CH1 Mean` subiu `1,41 mA` (`64,80 mA → 66,21 mA`) entre as duas fotos?
- Na 1ª foto (`4,00 ms/div`, janela de `40 ms`), o pino `PA5` — que acende o LED verde **`LD2`** — ficou em nível alto ~**39%** do tempo da janela visível.
- Na 2ª foto (`1,00 ms/div`, janela de `10 ms`), o `LD2` ficou aceso **68%** da tela. Como o LED `LD2` drena ~`3–4 mA` quando ativo, o maior *duty cycle* na janela da 2ª captura explica esse acréscimo de ~`1,4 mA` na média da tela: o consumo instantâneo do núcleo a 48 MHz permanece praticamente constante, e a economia real de energia vem diretamente da redução de **~13%** no tempo de computação (a potência constante, **-12,8% a -13,0% de energia por lote**).

### 3.4 Modo contínuo para medição isolada no jumper `JP6` (`IDD`)

O firmware principal (`Src/main.c`) também inclui modo de carga contínua (**zero RAM extra**) caso se deseje isolar apenas a corrente do MCU no jumper **`JP6` (`IDD`)** com multímetro:
- **Via botão azul `B1` (`PC13`):** executa 500 iterações seguidas de `N = 1000` (`~4,3 s` no Baseline / `~3,7 s` no Otimizado) com `LD2` aceso.
- **Via UART (`CMD_ENERGY_BURN`):** `.venv/bin/python -c "from tests.core.uart_client import ClientUART; from tests.run_bench import detect_serial_port; c = ClientUART(detect_serial_port()); print(c.energy_burn(1500)); c.serial.close()"`

