# Estudo Técnico: Smoothsort vs Arquitetura Atual do T3

> **Nota:** este documento registra a análise solicitada em equipe e uma implementação de referência validada em C11 (`int16_t`, iterativa, sem `malloc`). O código **não** integra o build do STM32 pelos motivos abaixo.

---

## Por que o Smoothsort mais atrapalha do que ajuda no estado atual

Na prática, adotar o Smoothsort agora quebraria pontos centrais já fechados e medidos no T3:

1. **Incompatível com o protocolo sem buffer (`CMD_PUSH` / `CMD_POP`):**
   - No T3, eliminamos o vetor de entrada na RAM para caber uma única `Heap` de `3000` elementos (`6.004 B`) dentro dos `8 KB` de SRAM do STM32F030R8. O MCU funciona como fila de prioridade incremental (`push` um a um, `pop` do máximo).
   - O **Smoothsort não é uma fila de prioridade incremental**: ele exige o vetor inteiro presente na memória para ordenar *in-place* em lote. Usá-lo obrigaria a descartar o protocolo atual ou reintroduzir um buffer completo na RAM (voltando ao problema de estouro/redução drástica de capacidade).
2. **Mais lento no caso médio/aleatório no Cortex-M0:**
   - Embora tenha pior caso $O(n \log n)$, o Smoothsort possui **constante multiplicativa maior** que o Heapsort: precisa manter a máscara de bits das árvores de Leonardo, consultar a tabela $L(k)$ e executar `sift` + `trinkle` a cada passo.
   - Como já observamos no próprio STM32F030R8 (`arm-none-eabi-gcc -O2`), algoritmos com mais estado ativo sofrem *register spilling* nos **8 registradores baixos (`r0–r7`)** do Cortex-M0 (foi exatamente o que fez `Binary+Floyd` e `4-ary+Floyd` perderem ~`7–9%` para o baseline, enquanto a `4-ary Top-Down XOR` de baixo uso de registradores ganhou **`+13,10%`**).
3. **Aumenta o código em Flash sem ganhar RAM útil:**
   - Exige a tabela de Leonardo e a lógica completa de `sift`/`trinkle`/`semitrinkle`, ocupando bem mais `.text` em Flash do que os **`292 bytes`** da `heap.o` otimizada atual, sem liberar SRAM diante da arquitetura atual de heap única.
4. **O único ganho real ($O(n)$) é restrito a entradas quase ordenadas:**
   - O Smoothsort só supera um Heapsort tradicional quando os dados já chegam praticamente ordenados. Nas nossas medições padrão (30 *seeds* aleatórias, $N = 1000$) e no pior caso, ele tende a ser mais lento.
5. **Desnecessário frente aos resultados já comprovados e perigoso na banca:**
   - O T3 exige **1 otimização algorítmica** medida antes e depois. Já temos **`-13,10%` no `TIM3`** (`8,526 ms → 7,409 ms`) e **`-12,8%` no osciloscópio** (`~7,80 ms → 6,80 ms`) validados na placa. Trocar para um algoritmo mais complexo e pior no caso aleatório só adicionaria risco na defesa (40% da nota).

---

## Resumo Comparativo

| Critério | `4-ary Top-Down XOR` (Oficial T3) | `Smoothsort` (Estudo) |
| --- | --- | --- |
| **Modelo de operação** | Incremental (`push` / `pop` sem buffer) | Em lote (*batch* sobre vetor completo) |
| **Compatível com o protocolo do T3** | **Sim** | **Não** |
| **Caso aleatório / pior caso no Cortex-M0** | $O(n \log_4 n)$, baixo *spill* (`-13,10%` vs baseline) | $O(n \log n)$ com constante maior e mais *spills* |
| **Entrada já / quase ordenada** | $O(n \log_4 n)$ | **$O(n)$** (única vantagem real) |
| **Tamanho do código (`heap.o`, `-O2`)** | **292 B** | Maior (tabela + `trinkle` + `sift`) |
| **Adequação ao T3** | **Alta — validada em placa e osciloscópio** | **Baixa — atrapalha protocolo e métricas** |

---

## Código de Referência em C11 (`int16_t`)

Implementação iterativa validada em desktop (`-std=c11 -O2 -Wall -Wextra -Wpedantic -Werror`) contra `qsort()` para tamanhos `0..3000`, vetores ordenados, invertidos, duplicatas, extremos (`-32768`, `32767`) e 30 *seeds* aleatórias:

```c
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Numeros de Leonardo L(k) = L(k-1) + L(k-2) + 1 (ate > 8000 elementos). */
static const uint16_t LEONARDO[] = {
    1u, 1u, 3u, 5u, 9u, 15u, 25u, 41u, 67u, 109u,
    177u, 287u, 465u, 753u, 1219u, 1973u, 3193u, 5167u, 8361u
};

/* Restaura a propriedade de max-heap em uma unica arvore de Leonardo de ordem k. */
static void smoothsort_sift(int16_t dados[], size_t raiz, unsigned int ordem)
{
    int16_t valor = dados[raiz];

    while (ordem > 1u) {
        size_t dir = raiz - 1u;
        size_t esq = raiz - 1u - LEONARDO[ordem - 2u];
        size_t maior_filho;
        unsigned int prox_ordem;

        if (dados[esq] >= dados[dir]) {
            maior_filho = esq;
            prox_ordem = ordem - 1u;
        } else {
            maior_filho = dir;
            prox_ordem = ordem - 2u;
        }

        if (valor >= dados[maior_filho]) {
            break;
        }

        dados[raiz] = dados[maior_filho];
        raiz = maior_filho;
        ordem = prox_ordem;
    }

    dados[raiz] = valor;
}

/* Mantem as raizes da floresta de Leonardo em ordem nao decrescente e reequilibra. */
static void smoothsort_trinkle(int16_t dados[], size_t raiz, uint32_t mascara, unsigned int ordem)
{
    int16_t valor = dados[raiz];

    while (mascara != 1u) {
        size_t passo = LEONARDO[ordem];
        size_t anterior = raiz - passo;

        if (dados[anterior] <= valor) {
            break;
        }

        if (ordem > 1u) {
            size_t dir = raiz - 1u;
            size_t esq = raiz - 1u - LEONARDO[ordem - 2u];
            if (dados[anterior] <= dados[esq] || dados[anterior] <= dados[dir]) {
                break;
            }
        }

        dados[raiz] = dados[anterior];
        raiz = anterior;

        /* Avanca a mascara ate a proxima arvore ativa a esquerda. */
        uint32_t m = mascara & ~1u;
        while ((m & 1u) == 0u) {
            m >>= 1u;
            ++ordem;
        }
        mascara = m;
    }

    dados[raiz] = valor;
    smoothsort_sift(dados, raiz, ordem);
}

static void smoothsort_semitrinkle(int16_t dados[], size_t raiz, uint32_t mascara, unsigned int ordem)
{
    if (mascara == 1u) {
        return;
    }
    size_t anterior = raiz - LEONARDO[ordem];
    if (dados[anterior] > dados[raiz]) {
        int16_t tmp = dados[raiz];
        dados[raiz] = dados[anterior];
        dados[anterior] = tmp;

        uint32_t m = mascara & ~1u;
        unsigned int ord = ordem;
        while ((m & 1u) == 0u) {
            m >>= 1u;
            ++ord;
        }
        smoothsort_trinkle(dados, anterior, m, ord);
    }
}

/* Ordena in-place em ordem crescente usando Smoothsort (Dijkstra). */
bool smoothsort_ordenar(int16_t dados[], size_t quantidade)
{
    if (quantidade == 0u) {
        return true;
    }
    if (dados == NULL || quantidade > 8000u) {
        return false;
    }
    if (quantidade == 1u) {
        return true;
    }

    uint32_t mascara = 1u;
    unsigned int ordem = 1u;

    /* Fase 1: constroi a floresta de Leonardo da esquerda para a direita. */
    for (size_t i = 1u; i < quantidade; ++i) {
        if ((mascara & 3u) == 3u) {
            mascara = (mascara >> 2u) | 1u;
            ordem += 2u;
        } else if (ordem == 1u) {
            mascara = (mascara << 1u) | 1u;
            ordem = 0u;
        } else {
            mascara = (mascara << (ordem - 1u)) | 1u;
            ordem = 1u;
        }

        bool ultimo_filho = (i + 1u == quantidade);
        if (ultimo_filho || (ordem > 0u && i + 1u + LEONARDO[ordem - 1u] >= quantidade)) {
            smoothsort_trinkle(dados, i, mascara, ordem);
        } else {
            smoothsort_sift(dados, i, ordem);
        }
    }

    /* Fase 2: desmonta as arvores da direita para a esquerda. */
    for (size_t i = quantidade - 1u; i > 0u; --i) {
        if (ordem <= 1u) {
            uint32_t m = mascara & ~1u;
            while ((m & 1u) == 0u) {
                m >>= 1u;
                ++ordem;
            }
            mascara = m;
        } else {
            mascara &= ~1u;
            mascara = (mascara << 2u) | 3u;
            ordem -= 2u;

            size_t dir = i - 1u;
            size_t esq = dir - LEONARDO[ordem];
            smoothsort_semitrinkle(dados, esq, mascara >> 1u, ordem + 1u);
            smoothsort_semitrinkle(dados, dir, mascara, ordem);
        }
    }

    return true;
}
```
