/*
 * worker.h - Üretici ve tüketici iş parçacıklarına verilen ortak bağlam.
 */
#ifndef WORKER_H
#define WORKER_H

#include "config.h"
#include "sync.h"

typedef struct {
    System *sys;
    const Config *cfg;
    ThreadInfo *info;
} Worker;

/* Kurtarma sonrası yeniden denemeden önceki geri çekilme süresi (ms). */
static inline long backoff_ms(const ThreadInfo *t)
{
    return 2 + (t->id * 3 + t->stats.aborts) % 7;
}

#endif /* WORKER_H */
