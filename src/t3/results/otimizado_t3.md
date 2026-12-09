# Otimizado (4-ary Top-Down XOR Cortex-M0) — Atividade T3 (N = 1000 `int16_t`)
- **Entradas distintas (`multi`):** 30 seeds (`1..30`)
- **Entradas repetidas (`fixed`):** 10 execuções com `seed = 42`
- **Validação:** 100% dos hashes FNV-1a conferidos entre PC e STM32.

## Otimização `-O0`
### Tempo de computação (apenas `heap_inserir` + `heap_remover_maximo`)
| Cenário | Plataforma | Média (µs) | Desvio Padrão (µs) | Mín (µs) | Máx (µs) | Ciclos Médios |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 30 entradas (`multi`) | PC | 58.453 | 1.138 | 56.000 | 60.958 | — |
| 30 entradas (`multi`) | STM32 (48 MHz) | 18690.008 | 43.485 | 18613.979 | 18783.604 | 897120 |
| 10 repetições (`fixed`) | PC | 26.821 | 12.734 | 19.625 | 58.209 | — |
| 10 repetições (`fixed`) | STM32 (48 MHz) | 18703.585 | 5.642 | 18693.479 | 18712.208 | 897772 |

### Memória de código e dados
| Métrica | PC (macOS arm64) | STM32F030R8 (Cortex-M0) |
| --- | ---: | ---: |
| Algoritmo isolado (`heap.o` `__text`/`.text`) | 1124 B | 676 B |
| Código da aplicação (`__text` / `.text`+`.isr`+`.rodata`) | 2544 B (seg `__TEXT`: 3041 B) | 11472 B |
| Dados inicializados (`.data` / `__got`) | 48 B | 12 B |
| Dados não-inicializados (`.bss` / `__bss`) | 18008 B | 6192 B (`heap`: 6004 B; + `heap/stack`: 1536 B) |

## Otimização `-O2`
### Tempo de computação (apenas `heap_inserir` + `heap_remover_maximo`)
| Cenário | Plataforma | Média (µs) | Desvio Padrão (µs) | Mín (µs) | Máx (µs) | Ciclos Médios |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 30 entradas (`multi`) | PC | 47.925 | 1.481 | 46.458 | 55.250 | — |
| 30 entradas (`multi`) | STM32 (48 MHz) | 7409.245 | 15.630 | 7381.917 | 7443.250 | 355644 |
| 10 repetições (`fixed`) | PC | 23.817 | 3.177 | 22.000 | 32.167 | — |
| 10 repetições (`fixed`) | STM32 (48 MHz) | 7413.365 | 3.206 | 7409.875 | 7420.042 | 355842 |

### Memória de código e dados
| Métrica | PC (macOS arm64) | STM32F030R8 (Cortex-M0) |
| --- | ---: | ---: |
| Algoritmo isolado (`heap.o` `__text`/`.text`) | 440 B | 292 B |
| Código da aplicação (`__text` / `.text`+`.isr`+`.rodata`) | 1232 B (seg `__TEXT`: 1716 B) | 7336 B |
| Dados inicializados (`.data` / `__got`) | 56 B | 12 B |
| Dados não-inicializados (`.bss` / `__bss`) | 18008 B | 6192 B (`heap`: 6004 B; + `heap/stack`: 1536 B) |
