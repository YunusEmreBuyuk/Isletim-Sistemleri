/*
 * sync.c - Tampon kilitleri ve koşul beklemeleri.
 *
 * Kural: "static" yardımcılar guard mutex'i tutulurken çağrılır; dışa açık
 * işlevler guard'ı kendileri alıp bırakır.
 */
#include "sync.h"

#include <string.h>

#include "common/utils.h"
#include "logger.h"

int sync_init(System *s, const Config *cfg)
{
    memset(s, 0, sizeof *s);
    atomic_init(&s->stop, false);
    if (pthread_mutex_init(&s->guard, NULL) != 0) {
        return -1;
    }
    for (int i = 0; i < cfg->buffer_count; i++) {
        Resource *res = &s->res[i];

        res->name = cfg->buffers[i].name;
        res->owner = NO_OWNER;
        res->last_change_us = now_us();
        if (buffer_init(&res->buffer, cfg->buffers[i].size) != 0
            || pthread_cond_init(&res->lock_free, NULL) != 0
            || pthread_cond_init(&res->not_full, NULL) != 0
            || pthread_cond_init(&res->not_empty, NULL) != 0) {
            return -1;
        }
        s->res_count++;
    }
    for (int i = 0; i < cfg->thread_count; i++) {
        s->thr[i].id = i;
        s->thr[i].cfg = &cfg->threads[i];
        s->thr[i].state = ST_RUNNING;
    }
    s->thr_count = cfg->thread_count;
    return 0;
}

void sync_destroy(System *s)
{
    for (int i = 0; i < s->res_count; i++) {
        buffer_destroy(&s->res[i].buffer);
        pthread_cond_destroy(&s->res[i].lock_free);
        pthread_cond_destroy(&s->res[i].not_full);
        pthread_cond_destroy(&s->res[i].not_empty);
    }
    pthread_mutex_destroy(&s->guard);
}

void sync_shutdown(System *s)
{
    pthread_mutex_lock(&s->guard);
    atomic_store(&s->stop, true);
    for (int i = 0; i < s->res_count; i++) {
        pthread_cond_broadcast(&s->res[i].lock_free);
        pthread_cond_broadcast(&s->res[i].not_full);
        pthread_cond_broadcast(&s->res[i].not_empty);
    }
    pthread_mutex_unlock(&s->guard);
}

/* İş parçacığı beklemekten vazgeçmeli mi? */
static bool cancelled(System *s, const ThreadInfo *t)
{
    return atomic_load(&s->stop) || t->abort_requested;
}

/* Kilidi alır; meşgulse bekler. */
static int acquire(System *s, ThreadInfo *t, int r)
{
    Resource *res = &s->res[r];

    if (cancelled(s, t)) {
        return -1;
    }
    res->requests++;
    if (res->owner != NO_OWNER) {
        uint64_t start = now_us();

        res->contended++;
        t->stats.blocks++;
        t->state = ST_WAIT_LOCK;
        t->wait_buffer = r;
        log_event("%s, %s kilidini bekliyor (sahibi: %s)", t->cfg->name,
                  res->name, s->thr[res->owner].cfg->name);
        while (res->owner != NO_OWNER && !cancelled(s, t)) {
            pthread_cond_wait(&res->lock_free, &s->guard);
        }
        t->state = ST_RUNNING;
        t->stats.lock_wait_us += now_us() - start;
        if (cancelled(s, t)) {
            return -1;
        }
    }
    res->owner = t->id;
    res->acquisitions++;
    log_event("%s, %s kilidini aldı", t->cfg->name, res->name);
    return 0;
}

/* Kilidi bırakır ve bekleyenleri uyandırır. */
static void release(System *s, ThreadInfo *t, int r)
{
    Resource *res = &s->res[r];

    res->owner = NO_OWNER;
    log_event("%s, %s kilidini bıraktı", t->cfg->name, res->name);
    pthread_cond_broadcast(&res->lock_free);
}

int sync_lock(System *s, ThreadInfo *t, int r)
{
    int rc;

    pthread_mutex_lock(&s->guard);
    rc = acquire(s, t, r);
    pthread_mutex_unlock(&s->guard);
    return rc;
}

void sync_unlock(System *s, ThreadInfo *t, int r)
{
    pthread_mutex_lock(&s->guard);
    release(s, t, r);
    pthread_mutex_unlock(&s->guard);
}

/* "Dolu değil" (want_space) ya da "boş değil" koşulunu bekler. */
static int wait_condition(System *s, ThreadInfo *t, int r, bool want_space)
{
    Resource *res = &s->res[r];
    int rc = 0;

    pthread_mutex_lock(&s->guard);
    /* Uyandıktan sonra koşul yeniden sınanır (sahte/geç uyanmalara karşı). */
    while (want_space ? buffer_full(&res->buffer)
                      : buffer_empty(&res->buffer)) {
        uint64_t start;

        release(s, t, r);
        t->stats.blocks++;
        t->state = want_space ? ST_WAIT_FULL : ST_WAIT_EMPTY;
        t->wait_buffer = r;
        log_event("%s bloke oldu: %s tamponu %s", t->cfg->name, res->name,
                  want_space ? "dolu" : "boş");
        start = now_us();
        while ((want_space ? buffer_full(&res->buffer)
                           : buffer_empty(&res->buffer))
               && !cancelled(s, t)) {
            pthread_cond_wait(want_space ? &res->not_full : &res->not_empty,
                              &s->guard);
        }
        t->state = ST_RUNNING;
        *(want_space ? &t->stats.full_wait_us : &t->stats.empty_wait_us) +=
            now_us() - start;
        if (acquire(s, t, r) != 0) {
            rc = -1;
            break;
        }
    }
    pthread_mutex_unlock(&s->guard);
    return rc;
}

int sync_wait_not_full(System *s, ThreadInfo *t, int r)
{
    return wait_condition(s, t, r, true);
}

int sync_wait_not_empty(System *s, ThreadInfo *t, int r)
{
    return wait_condition(s, t, r, false);
}

/* Doluluk ortalaması için "doluluk x süre" alanını günceller. */
static void account_occupancy(Resource *res, uint64_t now)
{
    res->occupancy_area +=
        (uint64_t)res->buffer.count * (now - res->last_change_us);
    res->last_change_us = now;
}

void sync_put(System *s, ThreadInfo *t, int r, long value)
{
    Resource *res = &s->res[r];
    Item item;

    pthread_mutex_lock(&s->guard);
    item.value = value;
    item.enqueued_us = now_us();
    account_occupancy(res, item.enqueued_us);
    if (buffer_put(&res->buffer, item)) {
        res->puts++;
        t->stats.produced++;
        log_event("%s üretti: %ld -> %s [%d/%d]", t->cfg->name, value,
                  res->name, res->buffer.count, res->buffer.capacity);
        pthread_cond_broadcast(&res->not_empty);
    }
    pthread_mutex_unlock(&s->guard);
}

long sync_take(System *s, ThreadInfo *t, int r)
{
    Resource *res = &s->res[r];
    Item item = { 0, 0 };
    uint64_t now;

    pthread_mutex_lock(&s->guard);
    now = now_us();
    account_occupancy(res, now);
    if (buffer_take(&res->buffer, &item)) {
        res->takes++;
        res->item_wait_us += now - item.enqueued_us;
        t->stats.consumed++;
        log_event("%s tüketti: %ld <- %s [%d/%d]", t->cfg->name, item.value,
                  res->name, res->buffer.count, res->buffer.capacity);
        pthread_cond_broadcast(&res->not_full);
    }
    pthread_mutex_unlock(&s->guard);
    return item.value;
}

bool sync_clear_abort(System *s, ThreadInfo *t)
{
    bool was;

    pthread_mutex_lock(&s->guard);
    was = t->abort_requested;
    t->abort_requested = false;
    pthread_mutex_unlock(&s->guard);
    return was;
}
