/*
 * producer.c - Belirli aralıklarla tamsayı üretip hedef tampona ekler.
 */
#include "producer.h"

#include "common/utils.h"

/* Her üreticinin değerleri ayırt edilebilsin diye kullanılan çarpan. */
#define VALUE_BASE 1000000L

/*
 * Değeri tampona ekler. Kurtarma nedeniyle vazgeçirilirse kısa süre bekleyip
 * aynı değerle yeniden dener; böylece üreticide veri kaybolmaz.
 */
static void deliver(Worker *w, long value)
{
    System *s = w->sys;
    ThreadInfo *t = w->info;
    int dst = t->cfg->dst;

    while (!atomic_load(&s->stop)) {
        if (sync_lock(s, t, dst) == 0 && sync_wait_not_full(s, t, dst) == 0) {
            sync_put(s, t, dst, value);
            sync_unlock(s, t, dst);
            return;
        }
        if (sync_clear_abort(s, t)) {
            sleep_ms(backoff_ms(t), &s->stop);
        }
    }
}

void *producer_main(void *arg)
{
    Worker *w = arg;
    System *s = w->sys;
    long sequence = 0;

    while (!atomic_load(&s->stop)) {
        sleep_ms(w->info->cfg->interval_ms, &s->stop); /* üretim süresi */
        if (!atomic_load(&s->stop)) {
            deliver(w, (w->info->id + 1) * VALUE_BASE + ++sequence);
        }
    }
    return NULL;
}
