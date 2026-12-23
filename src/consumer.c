/*
 * consumer.c - Üç davranış içerir:
 *   1) saf tüketici      : al, işle
 *   2) güvenli aktarıcı  : al, kilidi bırak, işle, hedefe ekle
 *   3) iç içe aktarıcı   : iki kilidi birlikte tutarak aktar (kilitlenmeye
 *                          açık; Deney 3 için bilinçli olarak sunulur)
 */
#include "consumer.h"

#include "common/utils.h"

/* Kaynaktan bir öğe alır. Başarılıysa 0 döndürür. */
static int fetch(Worker *w, long *value)
{
    System *s = w->sys;
    ThreadInfo *t = w->info;
    int src = t->cfg->src;

    if (sync_lock(s, t, src) != 0 || sync_wait_not_empty(s, t, src) != 0) {
        return -1;
    }
    *value = sync_take(s, t, src);
    sync_unlock(s, t, src);
    return 0;
}

/* Güvenli aktarımın ikinci yarısı: işlenmiş değeri hedefe ekler. */
static void forward(Worker *w, long value)
{
    System *s = w->sys;
    ThreadInfo *t = w->info;
    int dst = t->cfg->dst;

    if (sync_lock(s, t, dst) == 0 && sync_wait_not_full(s, t, dst) == 0) {
        sync_put(s, t, dst, value);
        sync_unlock(s, t, dst);
    } else if (sync_clear_abort(s, t)) {
        t->stats.dropped++; /* kurtarma: elde tutulan öğe feda edilir */
    }
}

/*
 * İç içe kilitli aktarım: önce kaynak, sonra hedef kilidi alınır. A>..>B ve
 * B>..>A yönündeki iş parçacıkları kilitleri zıt sırada aldığından döngüsel
 * bekleme oluşabilir. Vazgeçirilirse öğe henüz kaynaktan alınmadığı için
 * veri kaybı olmaz.
 */
static int move_nested(Worker *w)
{
    System *s = w->sys;
    ThreadInfo *t = w->info;
    int src = t->cfg->src;
    int dst = t->cfg->dst;
    long value;

    if (sync_lock(s, t, src) != 0 || sync_wait_not_empty(s, t, src) != 0) {
        return -1;
    }
    sleep_ms(w->cfg->delay_ms, &s->stop); /* çakışma penceresini genişletir */
    if (sync_lock(s, t, dst) != 0) {
        sync_unlock(s, t, src);
        return -1;
    }
    if (sync_wait_not_full(s, t, dst) != 0) {
        sync_unlock(s, t, src); /* dst kilidi zaten bırakılmıştır */
        return -1;
    }
    value = sync_take(s, t, src);
    sync_put(s, t, dst, value);
    sync_unlock(s, t, dst);
    sync_unlock(s, t, src);
    return 0;
}

void *consumer_main(void *arg)
{
    Worker *w = arg;
    System *s = w->sys;
    ThreadInfo *t = w->info;
    bool transfers = t->cfg->dst != NO_BUFFER;
    long value;

    while (!atomic_load(&s->stop)) {
        int rc = transfers && w->cfg->nested_locks ? move_nested(w)
                                                   : fetch(w, &value);

        if (rc != 0) {
            if (sync_clear_abort(s, t)) {
                sleep_ms(backoff_ms(t), &s->stop);
            }
            continue;
        }
        sleep_ms(t->cfg->interval_ms, &s->stop); /* hesaplama benzetimi */
        if (transfers && !w->cfg->nested_locks) {
            forward(w, value);
        }
    }
    return NULL;
}
