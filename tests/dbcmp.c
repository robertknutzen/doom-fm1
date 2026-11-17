/* SPDX-License-Identifier: GPL-3.0-only */
/* Lockstep check of the firmware's OPL core: firmware/src/dbopl2.c against the original dbopl (DOSBox's, Chocolate
 * Doom's C port) on a register trace from tests/opltrace.c ("microseconds register value" lines), the samples
 * between the writes generated in random-sized blocks, the same for both, and compared one by one.
 *   dbcmp TRACE.txt */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
void orig_init(void); void orig_write(unsigned, unsigned); void orig_gen(unsigned, int32_t *);
void new_init(void); void new_write(unsigned, unsigned); void new_gen(unsigned, int32_t *);

static uint64_t samples, differ;
static int64_t peak;
static uint32_t rnd = 12345u;
static int run(uint64_t n)                      /* n samples from both; 0 when they are the same */
{
    static int32_t a[512], b[512];
    while (n) {
        uint32_t k, i;
        rnd = rnd * 1664525u + 1013904223u;
        k = 1u + (rnd >> 16) % 512u;
        if (k > n) k = (uint32_t)n;
        memset(a, 0, sizeof a);
        orig_gen(k, a); new_gen(k, b);
        for (i = 0; i < k; i++) {
            if (a[i] != b[i] && !differ++) fprintf(stderr, "dbcmp: sample %llu: dbopl %d, dbopl2 %d\n", (unsigned long long)(samples + i), a[i], b[i]);
            if (llabs((long long)a[i]) > peak) peak = llabs((long long)a[i]);
        }
        samples += k; n -= k;
    }
    return differ != 0;
}

int main(int argc, char **argv)
{
    char line[128];
    uint64_t done = 0, us = 0;
    unsigned reg, val, writes = 0;
    unsigned long long t;
    FILE *f;
    if (argc != 2 || !(f = fopen(argv[1], "r"))) { fprintf(stderr, "usage: dbcmp TRACE.txt\n"); return 2; }
    orig_init(); new_init();
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%llu %x %x", &t, &reg, &val) != 3) continue;
        us = t;
        if (us * 49716u / 1000000u > done) { uint64_t n = us * 49716u / 1000000u - done; done += n; run(n); }
        orig_write(reg, val); new_write(reg, val);
        writes++;
    }
    fclose(f);
    run(49716u * 2u);                           /* the releases */
    printf("dbcmp %s: %u writes, %llu samples, peak %lld, %llu differ\n", argv[1], writes, (unsigned long long)samples, (long long)peak, (unsigned long long)differ);
    return differ ? 1 : 0;
}
