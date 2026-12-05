#include "bench_timer.h"
#include "main.h"

static volatile uint32_t tim3_overflows = 0u;
static uint64_t total_cycles = 0u;
static uint32_t op_count = 0u;

void TIM3_IRQHandler(void)
{
    if ((TIM3->SR & TIM_SR_UIF) != 0u) {
        TIM3->SR = ~TIM_SR_UIF;
        ++tim3_overflows;
    }
}

void bench_timer_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    (void)RCC->APB1ENR;

    TIM3->CR1 = 0u;
    TIM3->DIER = 0u;
    TIM3->PSC = 0u;
    TIM3->ARR = 0xFFFFu;
    TIM3->CNT = 0u;
    TIM3->EGR = TIM_EGR_UG;
    __DSB();
    TIM3->SR = 0u;
    (void)TIM3->SR;
    __DSB();

    NVIC_ClearPendingIRQ(TIM3_IRQn);
    TIM3->DIER = TIM_DIER_UIE;
    NVIC_SetPriority(TIM3_IRQn, 1u);
    NVIC_EnableIRQ(TIM3_IRQn);

    /* Configura PA5 (LD2 / Arduino D13) em alta velocidade e nivel inicial LOW */
    GPIOA->OSPEEDR |= (0x3u << (5u * 2u));
    LD2_GPIO_Port->BSRR = ((uint32_t)LD2_Pin << 16u);

    bench_timer_reset_stats();
}

void bench_timer_reset_stats(void)
{
    total_cycles = 0u;
    op_count = 0u;
}

void bench_timer_start(void)
{
    TIM3->CR1 = 0u;
    TIM3->DIER = 0u;
    TIM3->CNT = 0u;
    TIM3->SR = 0u;
    (void)TIM3->SR;
    __DSB();
    NVIC_ClearPendingIRQ(TIM3_IRQn);
    tim3_overflows = 0u;
    TIM3->DIER = TIM_DIER_UIE;
    __DSB();

    LD2_GPIO_Port->BSRR = LD2_Pin;
    TIM3->CR1 = TIM_CR1_CEN;
}

void bench_timer_stop_and_accumulate(void)
{
    TIM3->CR1 = 0u;
    LD2_GPIO_Port->BSRR = ((uint32_t)LD2_Pin << 16u);
    __DMB();

    uint16_t cnt = (uint16_t)TIM3->CNT;
    uint32_t ovf = tim3_overflows;
    if ((TIM3->SR & TIM_SR_UIF) != 0u && cnt < 0x8000u) {
        ++ovf;
        TIM3->SR = ~TIM_SR_UIF;
    }

    total_cycles += ((uint64_t)ovf << 16u) | (uint64_t)cnt;
    ++op_count;
}

void bench_timer_get_stats(uint64_t *out_total_cycles, uint32_t *out_op_count, uint32_t *out_sysclk_hz)
{
    if (out_total_cycles != NULL) {
        *out_total_cycles = total_cycles;
    }
    if (out_op_count != NULL) {
        *out_op_count = op_count;
    }
    if (out_sysclk_hz != NULL) {
        *out_sysclk_hz = SystemCoreClock;
    }
}
