/*
 * sync.h - Senkronizasyon yöneticisi (monitör).
 *
 * Tek bir pthread mutex'i (guard) tüm paylaşılan durumu korur. Her tamponun
 * bunun üzerine kurulmuş bir "tampon kilidi" (sahibi bilinen ikili mutex) ve
 * üç koşul değişkeni vardır: kilit boşaldı, dolu değil, boş değil.
 *
 * Sahiplik ve bekleme bilgisi açıkça tutulduğu için kilitlenme algılayıcı
 * tutarlı bir anlık görüntü alabilir; ayrıca kurtarma sırasında bekleyen bir
 * iş parçacığı güvenle vazgeçirilebilir (düz pthread_mutex_lock ile bu
 * mümkün değildir).
 */
#ifndef SYNC_H
#define SYNC_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "buffer.h"
#include "config.h"

#define NO_OWNER (-1)

/* Bir iş parçacığının o anki durumu. */
typedef enum {
    ST_RUNNING,    /* çalışıyor ya da uyuyor (ilerleyebilir) */
    ST_WAIT_LOCK,  /* bir tampon kilidini bekliyor           */
    ST_WAIT_FULL,  /* tampon dolu, yer açılmasını bekliyor   */
    ST_WAIT_EMPTY, /* tampon boş, veri bekliyor              */
    ST_DONE        /* sonlandı                               */
} ThreadState;

/* İş parçacığı başına tutulan ölçümler. */
typedef struct {
    long produced;        /* bir tampona eklediği öğe sayısı  */
    long consumed;        /* bir tampondan aldığı öğe sayısı  */
    long dropped;         /* kurtarma sırasında atılan öğe    */
    long aborts;          /* kurban seçilme sayısı            */
    long blocks;          /* toplam bloke olma sayısı         */
    uint64_t lock_wait_us;
    uint64_t full_wait_us;
    uint64_t empty_wait_us;
} ThreadStats;

/* Bir iş parçacığının senkronizasyon açısından görünümü. */
typedef struct {
    int id;
    const ThreadConfig *cfg;
    ThreadState state;
    int wait_buffer;      /* beklenen tampon (ST_WAIT_* iken)          */
    bool abort_requested; /* algılayıcı bu iş parçacığını kurban seçti */
    ThreadStats stats;
} ThreadInfo;

/* Bir tampon ve ona ait senkronizasyon nesneleri. */
typedef struct {
    const char *name;
    Buffer buffer;
    int owner; /* kilidi tutan iş parçacığı ya da NO_OWNER */
    pthread_cond_t lock_free;
    pthread_cond_t not_full;
    pthread_cond_t not_empty;
    /* ölçümler */
    long acquisitions;
    long requests;  /* kilit isteği sayısı                   */
    long contended; /* kilit meşgulken yapılan istek sayısı */
    long puts, takes;
    uint64_t item_wait_us;   /* öğelerin tamponda bekleme toplamı */
    uint64_t occupancy_area; /* doluluk x süre (ortalama için)    */
    uint64_t last_change_us;
} Resource;

/* Tüm sistemin paylaşılan durumu. */
typedef struct {
    pthread_mutex_t guard;
    Resource res[MAX_BUFFERS];
    ThreadInfo thr[MAX_THREADS];
    int res_count;
    int thr_count;
    atomic_bool stop;
} System;

int sync_init(System *s, const Config *cfg); /* 0: başarılı */
void sync_destroy(System *s);

/* Tüm bekleyenleri uyandırıp sistemi durdurur. */
void sync_shutdown(System *s);

/*
 * Aşağıdaki işlevlerde 0 başarıyı; -1 ise sistemin durduğunu ya da iş
 * parçacığının kilitlenme kurtarması için vazgeçirildiğini belirtir.
 */
int sync_lock(System *s, ThreadInfo *t, int r);
void sync_unlock(System *s, ThreadInfo *t, int r);

/*
 * r kilidi tutulurken çağrılır. Koşul sağlanana kadar kilidi bırakıp bekler.
 * 0 dönerse koşul sağlanmıştır ve kilit tutulmaktadır; -1 dönerse r kilidi
 * BIRAKILMIŞ durumdadır.
 */
int sync_wait_not_full(System *s, ThreadInfo *t, int r);
int sync_wait_not_empty(System *s, ThreadInfo *t, int r);

/* r kilidi tutulurken öğe ekler / çıkarır. */
void sync_put(System *s, ThreadInfo *t, int r, long value);
long sync_take(System *s, ThreadInfo *t, int r);

/* Kurban bayrağını okuyup temizler; ayarlıysa true döndürür. */
bool sync_clear_abort(System *s, ThreadInfo *t);

#endif /* SYNC_H */
