#include "heap.h"

void heap_inicializar(Heap *heap)
{
    heap->tamanho = 0u;
}

bool heap_esta_vazia(const Heap *heap)
{
    return heap->tamanho == 0u;
}

/** Insere elemento em uma Max-Heap 4-aria otimizada para Cortex-M0.
 * Usa shifts (>> 2), tamanho no offset 0 e chaves uint16_t (valor ^ 0x8000).
 */
bool heap_inserir(Heap *heap, int16_t valor)
{
    size_t indice = heap->tamanho;
    if (indice == HEAP_CAPACIDADE) {
        return false;
    }

    heap->tamanho = indice + 1u;
    uint16_t uval = (uint16_t)((uint16_t)valor ^ 0x8000u);
    uint16_t *dados = heap->dados;

    while (indice > 0u) {
        size_t pai = (indice - 1u) >> 2u;
        uint16_t vp = dados[pai];
        if (vp >= uval) {
            break;
        }
        dados[indice] = vp;
        indice = pai;
    }

    dados[indice] = uval;
    return true;
}

/** Remove o maior elemento da Max-Heap 4-aria (top-down com baixa pressao de registradores).
 * Usa busca sequencial nos 4 filhos contiguos via LDRH com offset imediato (#0/#2/#4/#6),
 * evitando spills de registradores no Cortex-M0.
 */
bool heap_remover_maximo(Heap *heap, int16_t *maior)
{
    size_t n = heap->tamanho;
    if (n == 0u) {
        return false;
    }

    uint16_t *dados = heap->dados;
    *maior = (int16_t)(dados[0] ^ 0x8000u);
    n -= 1u;
    heap->tamanho = n;
    if (n == 0u) {
        return true;
    }

    uint16_t ultimo = dados[n];
    size_t pai = 0u;
    size_t c = 1u;

    if (n > 4u) {
        size_t limit = n - 4u;
        do {
            uint16_t *p = dados + c;
            uint16_t best = p[0];
            size_t bi = c;

            uint16_t v = p[1];
            if (v > best) {
                best = v;
                bi = c + 1u;
            }
            v = p[2];
            if (v > best) {
                best = v;
                bi = c + 2u;
            }
            v = p[3];
            if (v > best) {
                best = v;
                bi = c + 3u;
            }

            if (ultimo >= best) {
                dados[pai] = ultimo;
                return true;
            }

            dados[pai] = best;
            pai = bi;
            c = (bi << 2u) + 1u;
        } while (c <= limit);
    }

    if (c < n) {
        uint16_t best = dados[c];
        size_t bi = c;
        while (++c < n) {
            uint16_t v = dados[c];
            if (v > best) {
                best = v;
                bi = c;
            }
        }
        if (best > ultimo) {
            dados[pai] = best;
            pai = bi;
        }
    }

    dados[pai] = ultimo;
    return true;
}
