#ifndef HEAP_H
#define HEAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HEAP_CAPACIDADE 3000u

/* Max-heap 4-aria com capacidade fixa, sem alocacao dinamica.
 * Layout otimizado para Cortex-M0: tamanho no offset 0 (acesso imediato)
 * e chaves int16_t mapeadas via XOR 0x8000 para uint16_t (habilita LDRH imediato).
 */
typedef struct {
    size_t tamanho;
    uint16_t dados[HEAP_CAPACIDADE];
} Heap;

/* Todas as funcoes exigem um ponteiro Heap valido. */
void heap_inicializar(Heap *heap);
bool heap_esta_vazia(const Heap *heap);
bool heap_inserir(Heap *heap, int16_t valor); /* false se cheia */
bool heap_remover_maximo(Heap *heap, int16_t *maior); /* false se vazia */

#endif
