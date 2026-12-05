#ifndef BENCH_TIMER_H
#define BENCH_TIMER_H

#include <stdint.h>

/**
 * Inicializa o TIM3 em 48 MHz (1 ciclo/tick) e configura PA5 (LD2/D13)
 * em alta velocidade para medicao externa via osciloscopio.
 */
void bench_timer_init(void);

/**
 * Zera os acumuladores de ciclos e contagem de operacoes medidas.
 */
void bench_timer_reset_stats(void);

/**
 * Inicia a medicao (reseta TIM3, coloca PA5 em nivel alto e habilita contagem).
 */
void bench_timer_start(void);

/**
 * Para o TIM3, coloca PA5 em nivel baixo e acumula os ciclos medidos.
 */
void bench_timer_stop_and_accumulate(void);

/**
 * Retorna os contadores acumulados e o clock atual da CPU em Hz.
 */
void bench_timer_get_stats(uint64_t *total_cycles, uint32_t *op_count, uint32_t *sysclk_hz);

#endif
