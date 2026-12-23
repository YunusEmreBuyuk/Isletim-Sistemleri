/*
 * logger.h - İş parçacığı güvenli olay günlüğü.
 *
 * Her satır, programın başlangıcından beri geçen süreyle damgalanır.
 * Ayrıntılı olaylar (üretim, tüketim, kilit) log_event() ile, her durumda
 * ekranda görülmesi gereken olaylar (kilitlenme, özet) log_alert() ile yazılır.
 */
#ifndef LOGGER_H
#define LOGGER_H

#include <stdbool.h>

/*
 * path    : günlük dosyası (NULL ise dosyaya yazılmaz)
 * console : ayrıntılı olaylar ekrana da basılsın mı
 * Başarıda 0, dosya açılamazsa -1 döndürür.
 */
int log_init(const char *path, bool console);

/* Ayrıntılı olay: dosyaya ve (sessiz kipte değilse) ekrana yazılır. */
void log_event(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Önemli olay: hem dosyaya hem de her zaman ekrana yazılır. */
void log_alert(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Günlüğü boşaltıp kapatır. */
void log_close(void);

#endif /* LOGGER_H */
