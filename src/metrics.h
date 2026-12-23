/*
 * metrics.h - Çalışma sonu performans özeti.
 */
#ifndef METRICS_H
#define METRICS_H

#include "deadlock.h"
#include "sync.h"

/*
 * Tüm iş parçacıkları sonlandıktan sonra çağrılır. Özeti yazar; csv_path
 * NULL değilse tek satırlık sonucu dosyaya ekler. Öğe sayıları tutarlıysa
 * 0, değilse -1 döndürür.
 */
int metrics_report(System *s, const Monitor *m, double seconds,
                   const char *name, const char *csv_path);

#endif /* METRICS_H */
