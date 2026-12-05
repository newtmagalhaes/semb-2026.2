# Baseline T3 — Atividade 1a (N = 1000 `int16_t`)
- **Entradas distintas (`multi`):** 30 seeds (`1..30`)
- **Entradas repetidas (`fixed`):** 10 execuções com `seed = 42`
- **Validação:** 100% dos hashes FNV-1a conferidos entre PC e STM32.

## Otimização `-O0`
### Tempo de computação (apenas `heap_inserir` + `heap_remover_maximo`)
| Cenário | Plataforma | Média (µs) | Desvio Padrão (µs) | Mín (µs) | Máx (µs) | Ciclos Médios |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 30 entradas (`multi`) | PC | 176.896 | 31.750 | 151.000 | 259.208 | — |
| 30 entradas (`multi`) | STM32 (48 MHz) | 19617.036 | 43.948 | 19517.854 | 19716.625 | 941618 |
| 10 repetições (`fixed`) | PC | 96.112 | 17.213 | 84.875 | 135.375 | — |
| 10 repetições (`fixed`) | STM32 (48 MHz) | 19614.010 | 6.101 | 19604.854 | 19623.500 | 941472 |

### Memória de código e dados
| Métrica | PC (macOS arm64) | STM32F030R8 (Cortex-M0) |
| --- | ---: | ---: |
| Algoritmo isolado (`heap.o` `__text`/`.text`) | 712 B | 404 B |
| Código da aplicação (`__text` / `.text`+`.isr`+`.rodata`) | 2132 B (seg `__TEXT`: 2621 B) | 11412 B |
| Dados inicializados (`.data` / `__got`) | 48 B | 12 B |
| Dados não-inicializados (`.bss` / `__bss`) | 18008 B | 6328 B (`heap`: 6004 B; + `heap/stack`: 1536 B) |

## Otimização `-O2`
### Tempo de computação (apenas `heap_inserir` + `heap_remover_maximo`)
| Cenário | Plataforma | Média (µs) | Desvio Padrão (µs) | Mín (µs) | Máx (µs) | Ciclos Médios |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 30 entradas (`multi`) | PC | 45.019 | 3.453 | 43.375 | 58.500 | — |
| 30 entradas (`multi`) | STM32 (48 MHz) | 8568.776 | 17.846 | 8528.104 | 8608.938 | 411301 |
| 10 repetições (`fixed`) | PC | 24.296 | 3.910 | 21.750 | 33.500 | — |
| 10 repetições (`fixed`) | STM32 (48 MHz) | 8564.859 | 2.935 | 8559.750 | 8569.792 | 411113 |

### Memória de código e dados
| Métrica | PC (macOS arm64) | STM32F030R8 (Cortex-M0) |
| --- | ---: | ---: |
| Algoritmo isolado (`heap.o` `__text`/`.text`) | 280 B | 208 B |
| Código da aplicação (`__text` / `.text`+`.isr`+`.rodata`) | 1072 B (seg `__TEXT`: 1556 B) | 7372 B |
| Dados inicializados (`.data` / `__got`) | 56 B | 12 B |
| Dados não-inicializados (`.bss` / `__bss`) | 18008 B | 6328 B (`heap`: 6004 B; + `heap/stack`: 1536 B) |
