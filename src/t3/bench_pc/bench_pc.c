#include "heap.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static Heap heap;
static int16_t input_buf[HEAP_CAPACIDADE];
static int16_t output_buf[HEAP_CAPACIDADE];

static void generate_prng_input(uint32_t seed, size_t n, int16_t *dst)
{
    uint32_t state = seed;
    for (size_t i = 0u; i < n; ++i) {
        state = state * 1664525u + 1013904223u;
        dst[i] = (int16_t)(state >> 16u);
    }
}

static uint32_t fnv1a_i16(const int16_t *values, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0u; i < n; ++i) {
        uint16_t u = (uint16_t)values[i];
        h = (h ^ (uint8_t)(u & 0xFFu)) * 16777619u;
        h = (h ^ (uint8_t)((u >> 8u) & 0xFFu)) * 16777619u;
    }
    return h;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "Uso: %s <n> <runs> <multi|fixed>\n", argv[0]);
        return 1;
    }

    size_t n = (size_t)strtoull(argv[1], NULL, 10);
    size_t runs = (size_t)strtoull(argv[2], NULL, 10);
    const char *mode = argv[3];

    if (n == 0u || n > HEAP_CAPACIDADE || runs == 0u) {
        fprintf(stderr, "Parametros invalidos: n=%zu, runs=%zu\n", n, runs);
        return 1;
    }

    int is_fixed = 0;
    if (strcmp(mode, "fixed") == 0) {
        is_fixed = 1;
    } else if (strcmp(mode, "multi") != 0) {
        fprintf(stderr, "Modo invalido: %s (use multi ou fixed)\n", mode);
        return 1;
    }

    printf("run,seed,elapsed_ns,elapsed_us,result_hash\n");

    for (size_t r = 0u; r < runs; ++r) {
        uint32_t seed = is_fixed ? 42u : (uint32_t)(r + 1u);
        generate_prng_input(seed, n, input_buf);
        heap_inicializar(&heap);

        struct timespec t0;
        struct timespec t1;
        clock_gettime(CLOCK_MONOTONIC_RAW, &t0);

        for (size_t i = 0u; i < n; ++i) {
            if (!heap_inserir(&heap, input_buf[i])) {
                fprintf(stderr, "Erro em heap_inserir na iteracao %zu\n", i);
                return 1;
            }
        }
        for (size_t i = 0u; i < n; ++i) {
            if (!heap_remover_maximo(&heap, &output_buf[i])) {
                fprintf(stderr, "Erro em heap_remover_maximo na iteracao %zu\n", i);
                return 1;
            }
        }

        clock_gettime(CLOCK_MONOTONIC_RAW, &t1);

        for (size_t i = 1u; i < n; ++i) {
            if (output_buf[i] > output_buf[i - 1u]) {
                fprintf(stderr, "Ordem invalida na execucao %zu pos %zu\n", r, i);
                return 1;
            }
        }

        uint64_t ns = (uint64_t)(t1.tv_sec - t0.tv_sec) * 1000000000ULL +
                      (uint64_t)(t1.tv_nsec - t0.tv_nsec);
        double us = (double)ns / 1000.0;
        uint32_t hash = fnv1a_i16(output_buf, n);

        printf("%zu,%u,%" PRIu64 ",%.3f,0x%08x\n", r + 1u, seed, ns, us, hash);
    }

    return 0;
}
