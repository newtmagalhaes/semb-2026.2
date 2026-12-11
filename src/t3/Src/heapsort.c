#include "heap.h"
#include "heapsort.h"

/* Reserva estatica: nao ocupa a pilha e dispensa malloc. */
static Heap area_de_trabalho;

/** Heapsort
 * @param dados array de entrada
 * @param quantidade tamanho do array
 * @return Retorna `true` caso operação tenha sido concluída com éxito.
 * @note Esta operação altera o vetor de entrada, é uma operação "inplace".
 *
 * Utiliza uma Heap estática para inserir os elementos e depois removê-los de
 * forma ordenada para o array
 */
bool heapsort_ordenar(int8_t dados[], size_t quantidade) {
    if (quantidade > HEAP_CAPACIDADE ||
        (quantidade != 0 && dados == NULL)) {
        return false;
    }

    area_de_trabalho.tamanho = 0;
    size_t i;
	int8_t maior;

    for (i = 0; i < quantidade; ++i) {
        if (!heap_inserir(&area_de_trabalho, dados[i])) {
            return false; /* impossivel com o limite ja verificado */
        }
    }

    for (i = quantidade; i > 0; --i) {
        if (!heap_remover_maximo(&area_de_trabalho, &maior)) {
            return false; /* impossivel apos quantidade insercoes */
        }
        dados[i - 1u] = maior;
    }
    return true;
}
