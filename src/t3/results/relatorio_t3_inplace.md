# Relatório T3 — Sistemas Embarcados (STM32F030R8 vs PC)

Comparação experimental entre o **Heapsort Base** (`heapsort_ordenar`, usando `static Heap area_de_trabalho` em `Src/heapsort.c` + `Src/heap.c`) e o **Heapsort In-Place Otimizado** (`heapsort`, ordenação diretamente no vetor de entrada em `Src/standard.c`), sobre o código consolidado na branch `main` (commit `4a5d85f`, `feat: heapsort inplace`).

---

## 1. Condições Experimentais Equivalentes (PC e STM32)

Para cumprir a exigência de medir PC e STM32 exatamente nas mesmas condições, ambos os ambientes executaram o **mesmo algoritmo**, **mesmo tamanho e tipo de entrada** e **mesma regra de inicialização**:

| Parâmetro | STM32 (Alvo Embarcado) | PC (Host Desktop) |
| :--- | :--- | :--- |
| **Plataforma / CPU** | NUCLEO-F030R8 (`STM32F030R8Tx`, ARM Cortex-M0 @ 48 MHz, 64 KiB Flash, 8 KiB SRAM) | Apple M5 (`arm64`, macOS `arm64-apple-darwin27.2.0`) |
| **Compilador** | `arm-none-eabi-gcc` 15.3.1 (`-mcpu=cortex-m0 -mthumb --specs=nano.specs`) | Apple Clang 21.0.0 (`-std=gnu11 -Wall`) |
| **Vetor de entrada** | `static int8_t heap_data[3200]` (`HEAP_CAPACIDADE = 3200u`, `3.200 B`) | `static int8_t heap_data[3200]` (`HEAP_CAPACIDADE = 3200u`, `3.200 B`) |
| **Padrão de entrada** | `inicializa_heap_data`: `v++` de `int8_t` (`-128..127` repetido 12,5×) 1× antes do `while(1)` | Mesma inicialização; medido tanto em **Steady-state** (`while(1)` já ordenado) quanto **Unsorted** (re-inicializado fora do timer) |
| **Otimização de compilação** | `-O0` (Debug padrão CubeIDE — usado no osciloscópio) e referência em `-O2` | `-O0` e `-O2` (30 execuções cronometradas com `clock_gettime(CLOCK_MONOTONIC_RAW)`) |
| **Equivalência funcional** | Verificada: ambos produzem saída idêntica (`min = -128`, `max = 127`) | `memcmp` byte-a-byte aprovado nas 2 passagens (`EQUIVALENCE_OK`) |

> **Observação metodológica sobre `int16_t → int8_t`:** A redução para `int8_t` permitiu dobrar a capacidade de `1600` para `3200` elementos dentro dos `8 KiB` de SRAM do STM32F030R8, mas ela é uma **condição fixa igual** entre Base e Otimizado (não a otimização avaliada). Conforme o enunciado do T3, a **otimização algorítmica** apresentada é a substituição do Heapsort com buffer auxiliar (`area_de_trabalho`) pelo **Heapsort In-Place com construção bottom-up**, mantendo a entrada rigorosamente idêntica (`int8_t`, `N = 3200`).

---

## 2. Resultados — Tempo de Computação (Excluindo I/O)

### 2.1. STM32F030R8 (Osciloscópio Tektronix MSO 4034B — `-O0`, 9 Dez 2026)

Medição via pulso de GPIO no loop `while(1)` (somente a chamada de ordenação entre bordas):

| Métrica no Osciloscópio | Base (`heapsort_ordenar`) | Otimizado (`heapsort` in-place) | Ganho / Variação |
| :--- | :---: | :---: | :---: |
| **Tempo pelos cursores (`Δ`, `a–b`)** | `79,10 ms` | `60,90 ms` | **`-23,01%`** (`1,30×` mais rápido) |
| **Largura automática (`-Width`, média)** | `79,57 ms` (`σ = 5,398 µs`) | `61,06 ms` (`σ = 3,091 µs`) | **`-23,26%`** (`1,30×` mais rápido) |
| **Faixa `-Width` (`Min`–`Max`)** | `79,56 – 79,58 ms` | `61,06 – 61,07 ms` | Estável (desvio `< 0,01%`) |

### 2.2. PC (`Apple M5`, 30 execuções por cenário)

| Perfil de Compilação / Cenário | Base (`heapsort_ordenar`) | Otimizado (`heapsort` in-place) | Ganho / Variação |
| :--- | :---: | :---: | :---: |
| **`-O0` Steady-state (equivalente ao `while(1)`)** | `272,315 µs` (`σ = 59,971 µs`, min `227,666 µs`) | `234,778 µs` (`σ = 66,823 µs`, min `178,833 µs`) | **`-13,8%`** (`1,16×`) |
| **`-O0` Unsorted (vetor re-inicializado fora do timer)** | `213,469 µs` (`σ = 45,785 µs`, min `182,875 µs`) | `182,576 µs` (`σ = 49,980 µs`, min `144,625 µs`) | **`-14,5%`** (`1,17×`) |
| **`-O2` Steady-state (`while(1)`)** | `82,542 µs` (`σ = 13,574 µs`, min `70,709 µs`) | `88,906 µs` (`σ = 3,482 µs`, min `85,916 µs`) | `+7,7%` (empate técnico) |
| **`-O2` Unsorted (re-inicializado)** | `72,478 µs` (`σ = 6,133 µs`, min `69,750 µs`) | `84,754 µs` (`σ = 17,597 µs`, min `75,042 µs`) | `+16,9%` |

**Fator de escala STM32 vs PC (`-O0` Steady-state):** `79,10 ms / 272,315 µs ≈ 290×` na versão Base e `60,90 ms / 234,778 µs ≈ 259×` na versão In-Place.

---

## 3. Resultados — Memória de Código e Memória de Dados

### 3.1. STM32F030R8 (`arm-none-eabi-size` em ELF e `.o`)

> **Nota sobre `bss` no linker STM32:** `arm-none-eabi-size` (formato Berkeley) inclui os `1.536 B` reservados por `._user_heap_stack` (`0x200` heap + `0x400` stack mínimos no `STM32F030R8TX_FLASH.ld`). Por isso apresentamos tanto a seção `.bss` estática real (`size -A`) quanto o total Berkeley (`data + bss` de `8.192 B` disponíveis).

| Escopo / Seção (`-O0` Debug — build do osciloscópio) | Base (`heapsort_ordenar`) | Otimizado (`heapsort` in-place) | Diferença |
| :--- | :---: | :---: | :---: |
| **Código isolado do algoritmo** (`heap.o + heapsort.o` vs `standard.o`) | `548 B` (`360 + 188 B`) | **`232 B`** | **`-316 B` (`-57,7%`)** |
| **Código total da aplicação (`Flash`: `text + data`)** | `5.640 B` (`5.628 + 12 B`) | **`5.324 B`** (`5.312 + 12 B`) | **`-316 B` (`-5,6%`)** |
| **Dados auxiliares do algoritmo (`area_de_trabalho`)** | `3.204 B` | **`0 B`** | **`-3.204 B` (`-100,0%`)** |
| **Dados estáticos da aplicação (`data + .bss` real)** | `6.448 B` (`12 + 6.436 B`) | **`3.244 B`** (`12 + 3.232 B`) | **`-3.204 B` (`-49,7%`)** |
| **SRAM ocupada c/ reserva heap+stack (`8.192 B` total)** | `7.984 B` (**97,5% da SRAM!**) | **`4.784 B`** (**58,4% da SRAM**) | **`-3.200 B` livres extra** |

Referência em **`-O2` Release** no STM32:
- **Código isolado do algoritmo:** `264 B` (`heap.o 148 B + heapsort.o 116 B`) → **`152 B`** (`standard.o`), redução de **`-112 B` (`-42,4%`)**.
- **Flash total (`text + data`):** `3.936 B` → **`3.824 B`** (`-112 B`).
- **Dados estáticos (`data + .bss` real):** `6.448 B` → **`3.244 B`** (`-3.204 B`), `area_de_trabalho` (`3.204 B`) completamente eliminada.

### 3.2. PC (`size -m` em objetos Mach-O e binários ligados)

| Escopo / Seção (`-O0` no Apple M5) | Base (`heapsort_ordenar`) | Otimizado (`heapsort` in-place) | Diferença |
| :--- | :---: | :---: | :---: |
| **Código isolado do algoritmo (`__text` em `.o`)** | `992 B` (`heap.o 644 + heapsort.o 348 B`) | **`420 B`** (`standard.o`) | **`-572 B` (`-57,7%`)** |
| **Código total do binário (`__text`)** | `2.288 B` | **`1.716 B`** | **`-572 B` (`-25,0%`)** |
| **Dados auxiliares do algoritmo (`__bss` em `.o`)** | `3.208 B` (`3.200 + 8 B` de `size_t` 64 bits) | **`0 B`** | **`-3.208 B` (`-100,0%`)** |
| **Dados totais da aplicação (`__bss` no binário)** | `6.408 B` | **`3.200 B`** | **`-3.208 B` (`-50,1%`)** |

Referência em **`-O2`** no PC:
- **Código isolado do algoritmo (`__text`):** `452 B` (`260 + 192 B`) → **`180 B`** (`standard.o`), **`-272 B` (`-60,2%`)**.
- **Código total (`__text`):** `1.604 B` → **`1.332 B`** (`-272 B`); **`__bss` total:** `6.408 B` → **`3.200 B`** (`-3.208 B`).

---

## 4. Resultados — Corrente, Potência e Energia no STM32

As medições de corrente foram feitas com o osciloscópio Tektronix MSO 4034B (`CH1`, `10,0 mA/div`, `20,0 ms/div`, `5,00 MS/s`, 1M pontos) com o pino de trigger (`CH2`) desligado para não somar consumo externo de GPIO/LED na corrente média. A energia por execução é calculada por $E = V \cdot I_{\text{média}} \cdot \Delta t$.

| Parâmetro | Base (`heapsort_ordenar`) | Otimizado (`heapsort` in-place) | Variação |
| :--- | :---: | :---: | :---: |
| **Corrente média (`CH1 Mean`, CH2 desligado)** | `65,86 mA` (`σ = 294,8 µA`) | `66,35 mA` (`σ = 360,0 µA`) | `+0,74%` (constante) |
| **Faixa `Min`–`Max` de `CH1` (ripple 60 Hz)** | `65,43 – 66,49 mA` | `65,73 – 67,12 mA` | Ripple senoidal ~12 ciclos/200 ms |
| **Tempo por execução (`Δ` cursores)** | `79,10 ms` | `60,90 ms` | **`-23,01%`** |
| **Potência média em `5,00 V` (trilho USB)** | `329,30 mW` | `331,75 mW` | `+0,74%` |
| **Energia por execução @ `5,00 V` (USB)** | **`26,05 mJ`** (`26,20 mJ` c/ `-Width`) | **`20,20 mJ`** (`20,26 mJ` c/ `-Width`) | **`-22,44%`** (`-22,69%` c/ `-Width`) |
| **Potência média em `3,33 V` (ref. VDD MCU)** | `219,31 mW` | `220,95 mW` | `+0,74%` |
| **Energia por execução @ `3,33 V` (ref. VDD)** | **`17,35 mJ`** | **`13,46 mJ`** | **`-22,44%`** (`-3,89 mJ`) |

> **Observação sobre corrente nas capturas de tempo (`CH2` ativo):** Durante a medição com pino de trigger (`CH2` ligado), a corrente média medida foi `71,93 mA` (Base) e `67,68 mA` (In-Place); para cálculo energético usa-se a captura dedicada de energia com `CH2` desligado (`65,86 mA` vs `66,35 mA`), evitando distorção por corrente de saída do GPIO.
>
> **Explicação do ripple de 60 Hz no traço amarelo:** Na janela total de `200 ms` (`10 divs × 20 ms/div`), observam-se cerca de `12` ciclos senoidais (`12 / 0,2 s = 60 Hz`), característico de acoplamento/ripple da rede elétrica na alimentação/ponta de corrente, o que explica a pequena diferença de `0,49 mA` (`+0,74%`) entre as duas médias — menor que a amplitude pico-a-pico do ripple (`~1,06 mA` a `1,39 mA`).

### Capturas do Osciloscópio

| Tempo Base (`79,10 ms` / `-Width 79,57 ms`) | Energia Base (`65,86 mA`) |
| :---: | :---: |
| ![Tempo Heapsort Base](images_inplace/tempo_base.jpg) | ![Energia Heapsort Base](images_inplace/energia_base.jpg) |

| Tempo In-Place (`60,90 ms` / `-Width 61,06 ms`) | Energia In-Place (`66,35 mA`) |
| :---: | :---: |
| ![Tempo Heapsort In-Place](images_inplace/tempo_inplace.jpg) | ![Energia Heapsort In-Place](images_inplace/energia_inplace.jpg) |

---

## 5. Análise dos Resultados e Guia de Defesa (40% da Nota)

### 5.1. Por que o Heapsort In-Place reduziu ~50% da RAM, ~58% do código do algoritmo e ~23% do tempo no STM32?
1. **Memória de Dados (`6.448 B → 3.244 B`, `-3.204 B`):**
   - A versão Base declarava uma segunda cópia estática completa em `Src/heapsort.c`: `static Heap area_de_trabalho;` (`3.200 B` para `dados[]` + `4 B` de `size_t tamanho` no Cortex-M0 = `3.204 B`). Somada a `heap_data` (`3.200 B`) e às reservas mínimas de stack/heap do linker (`1.536 B`), a aplicação chegava a **7.984 B de 8.192 B (97,5% da SRAM do STM32F030R8)** — à beira de um stack overflow.
   - O Heapsort In-Place (`Src/standard.c`) usa o próprio vetor `arr[]` tanto para construir a Max-Heap quanto para armazenar os elementos já extraídos no final (`arr[i] ↔ arr[0]`), exigindo **espaço auxiliar $O(1)$** (apenas variáveis escalares locais em registradores/stack). Isso liberou **`3.204 B`** (`~39%` da SRAM total do chip).
2. **Tempo e Memória de Código no STM32 (`79,10 ms → 60,90 ms`, `-23,0%`; `548 B → 232 B`, `-57,7%`):**
   - **Construção bottom-up em $O(n)$ vs inserção repetida em $O(n \log n)$:** A Base chama `heap_inserir` $n$ vezes, onde cada elemento pode subir até a raiz ($O(\log n)$ por elemento). O In-Place começa na metade do vetor (`for (int i = n/2 - 1; i >= 0; i--)`) e aplica `heapify` (sift-down), cuja soma matemática é limitada por $O(n)$ pois a maioria dos nós já está perto das folhas.
   - **Zero overhead de abstração em `-O0`:** No CubeIDE Debug (`-O0`), a versão Base executa $2N = 6.400$ chamadas externas para `heap_inserir` e `heap_remover_maximo` em outro arquivo (`Src/heap.c`), pagando prólogo/epílogo de pilha (`PUSH/POP`), validação de ponteiros e indireção de struct `heap->dados[i]` a cada iteração. O In-Place concentra o `heapify` em um único loop enxuto em `standard.c`.
3. **Por que no PC com `-O2` a diferença de tempo praticamente some (e Base chega a empatar/vencer)?**
   - Com `-O2`, o Clang faz **inlining** completo de `heap_inserir`/`heap_remover_maximo` e remove o overhead de chamada de função; além disso, `area_de_trabalho` (`3,2 KB`) cabe folgada na **cache L1** do Apple M5. Já no **STM32F030R8** (Cortex-M0 a 48 MHz, sem cache de dados, compilado em `-O0` no CubeIDE e com apenas `8 KiB` de SRAM), o ganho algorítmico e estrutural aparece integralmente em tempo (`-23,0%`), energia (`-22,4%`) e SRAM (`-50%`).
4. **Por que o cenário Steady-state (já ordenado) foi mais lento que o vetor inicial (`Unsorted`) no PC?**
   - É uma propriedade clássica do **Max-Heapsort**: quando o vetor de entrada já está ordenado crescentemente (`-128 .. 127`), todos os menores valores ficam nas primeiras posições e os maiores no fim. Para transformar um vetor crescente em uma Max-Heap, quase todos os elementos precisam atravessar toda a altura da árvore (`heapify` / `sift-up` máximo), gerando mais trocas e comparações do que o padrão dente-de-serra inicial. Por isso o `while(1)` do STM32 (após a 1ª passagem) mede sempre esse regime estacionário consistente.
5. **Por que a energia caiu `-22,4%` mesmo com corrente média constante (`~66 mA`)?**
   - Como o STM32 permanece em modo ativo (`Run` a 48 MHz, sem `WFI`/sleep entre ciclos), a potência instantânea $P = V \cdot I$ depende essencialmente do clock e dos periféricos ligados (~`330 mW` a `5 V`). Reduzir o tempo de computação em `23%` faz o processador gastar `22,4%` menos Joules para concluir a mesma ordenação (`26,05 mJ → 20,20 mJ` @ `5,00 V`), permitindo que, em uma aplicação real, a CPU volte mais cedo para `Sleep/Stop mode`.
