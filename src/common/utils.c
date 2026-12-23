/*
 * utils.c - Zaman, uyku ve dizgi yardımcıları.
 */
#include "utils.h"

#include <ctype.h>
#include <string.h>
#include <time.h>

/* Uzun beklemelerde durdurma bayrağının denetlenme aralığı (ms). */
#define SLEEP_SLICE_MS 50

uint64_t now_us(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

void sleep_ms(long ms, const atomic_bool *stop)
{
    /*
     * Mutlak bitiş anı kullanılır; dilim başına oluşan küçük zamanlayıcı
     * gecikmeleri birikip toplam süreyi uzatmaz.
     */
    uint64_t deadline = now_us() + (uint64_t)(ms > 0 ? ms : 0) * 1000u;

    for (;;) {
        uint64_t now = now_us();
        uint64_t slice;
        struct timespec ts;

        if (now >= deadline || (stop != NULL && atomic_load(stop))) {
            return;
        }
        slice = deadline - now;
        if (slice > SLEEP_SLICE_MS * 1000u) {
            slice = SLEEP_SLICE_MS * 1000u;
        }
        ts.tv_sec = 0;
        ts.tv_nsec = (long)slice * 1000L;
        nanosleep(&ts, NULL); /* erken uyanırsa döngü kalanı tamamlar */
    }
}

char *trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s)) {
        s++;
    }
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        *--end = '\0';
    }
    return s;
}
