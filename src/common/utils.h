/*
 * utils.h - Projenin her yerinde kullanılan küçük yardımcı işlevler.
 */
#ifndef UTILS_H
#define UTILS_H

#include <stdatomic.h>
#include <stdint.h>

/* Monoton saatten mikrosaniye cinsinden şimdiki zamanı döndürür. */
uint64_t now_us(void);

/*
 * Verilen süre (ms) kadar uyur. Standart sleep() yalnızca saniye çözünürlüğü
 * sunduğu için nanosleep() kullanılır. Uzun beklemeler küçük dilimlere
 * bölünür; böylece *stop bayrağı kalktığında iş parçacığı hemen döner.
 */
void sleep_ms(long ms, const atomic_bool *stop);

/* Dizginin başındaki ve sonundaki boşlukları yerinde siler. */
char *trim(char *s);

#endif /* UTILS_H */
