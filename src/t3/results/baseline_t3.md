# Baseline (Binary Heap) — Atividade T3 (N = 1000 `int16_t`)
- **Entradas distintas (`multi`):** 30 seeds (`1..30`)
- **Entradas repetidas (`fixed`):** 10 execuções com `seed = 42`
- **Validação:** 100% dos hashes FNV-1a conferidos entre PC e STM32.

## Otimização `-O0`
### Tempo de computação (apenas `heap_inserir` + `heap_remover_maximo`)
| Cenário | Plataforma | Média (µs) | Desvio Padrão (µs) | Mín (µs) | Máx (µs) | Ciclos Médios |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 30 entradas (`multi`) | PC | 122.345 | 5.059 | 117.792 | 139.375 | — |
| 30 entradas (`multi`) | STM32 (48 MHz) | 19678.165 | 43.611 | 19578.500 | 19777.479 | 944552 |
| 10 repetições (`fixed`) | PC | 98.642 | 15.586 | 81.250 | 121.041 | — |
| 10 repetições (`fixed`) | STM32 (48 MHz) | 19673.427 | 5.684 | 19662.750 | 19680.000 | 944324 |

### Memória de código e dados
| Métrica | PC (macOS arm64) | STM32F030R8 (Cortex-M0) |
| --- | ---: | ---: |
| Algoritmo isolado (`heap.o` `__text`/`.text`) | 712 B | 404 B |
| Código da aplicação (`__text` / `.text`+`.isr`+`.rodata`) | 2132 B (seg `__TEXT`: 2621 B) | 11232 B |
| Dados inicializados (`.data` / `__got`) | 48 B | 12 B |
| Dados não-inicializados (`.bss` / `__bss`) | 18008 B | 6192 B (`heap`: 6004 B; + `heap/stack`: 1536 B) |

## Otimização `-O2`
### Tempo de computação (apenas `heap_inserir` + `heap_remover_maximo`)
| Cenário | Plataforma | Média (µs) | Desvio Padrão (µs) | Mín (µs) | Máx (µs) | Ciclos Médios |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 30 entradas (`multi`) | PC | 38.264 | 2.212 | 36.375 | 43.833 | — |
| 30 entradas (`multi`) | STM32 (48 MHz) | 8526.219 | 18.560 | 8489.042 | 8573.521 | 409258 |
| 10 repetições (`fixed`) | PC | 24.659 | 3.577 | 22.000 | 33.084 | — |
| 10 repetições (`fixed`) | STM32 (48 MHz) | 8524.573 | 3.080 | 8520.500 | 8531.833 | 409180 |

### Memória de código e dados
| Métrica | PC (macOS arm64) | STM32F030R8 (Cortex-M0) |
| --- | ---: | ---: |
| Algoritmo isolado (`heap.o` `__text`/`.text`) | 280 B | 208 B |
| Código da aplicação (`__text` / `.text`+`.isr`+`.rodata`) | 1072 B (seg `__TEXT`: 1556 B) | 7252 B |
| Dados inicializados (`.data` / `__got`) | 56 B | 12 B |
| Dados não-inicializados (`.bss` / `__bss`) | 18008 B | 6192 B (`heap`: 6004 B; + `heap/stack`: 1536 B) |
