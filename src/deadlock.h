/*
 * deadlock.h - Kilitlenme algılama ve izleme iş parçacığı.
 */
#ifndef DEADLOCK_H
#define DEADLOCK_H

#include <pthread.h>

#include "config.h"
#include "sync.h"

typedef struct {
    System *sys;
    const Config *cfg;
    pthread_t thread;
    long detected;    /* algılanan kilitlenme sayısı     */
    long recovered;   /* seçilen kurban sayısı           */
    long checks;      /* yapılan denetim sayısı          */
    double first_at;  /* ilk kilitlenme anı (sn), yoksa -1 */
    uint64_t start_us;
} Monitor;

/* İzleyici iş parçacığını başlatır. 0: başarılı. */
int monitor_start(Monitor *m, System *s, const Config *cfg);

/* Sistem durdurulduktan sonra izleyicinin bitmesini bekler. */
void monitor_join(Monitor *m);

#endif /* DEADLOCK_H */
