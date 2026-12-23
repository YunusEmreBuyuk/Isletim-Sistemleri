/*
 * deadlock.c - Bekleme grafiği (Wait-for Graph) üzerinde kilitlenme analizi.
 *
 * İki tür bekleme vardır:
 *   - Kilit beklemesi (VE kenarı): yalnızca kilidin sahibi ilerlerse çözülür.
 *   - Tampon beklemesi (VEYA kenarı): dolu tampon için onu tüketenlerden,
 *     boş tampon için onu üretenlerden HERHANGİ BİRİ ilerlerse çözülür.
 * Basit döngü araması VEYA kenarlarında yanlış alarm verir. Bu yüzden önce
 * "ilerleyebilir" kümesi sabit noktaya kadar büyütülür; kümeye giremeyen
 * bekleyenler gerçekten kilitlenmiştir. Döngü, bu küme içinde aranır.
 */
#include "deadlock.h"

#include <stdio.h>
#include <string.h>

#include "common/utils.h"
#include "logger.h"

/* j, i'nin beklediği koşulu değiştirebilecek bir iş parçacığı mı? */
static bool can_unblock(const System *s, int i, int j)
{
    const ThreadInfo *t = &s->thr[i];
    int r = t->wait_buffer;

    switch (t->state) {
    case ST_WAIT_LOCK:
        return s->res[r].owner == j;
    case ST_WAIT_FULL:
        return s->thr[j].cfg->src == r;
    case ST_WAIT_EMPTY:
        return s->thr[j].cfg->dst == r;
    default:
        return false;
    }
}

/* Beklenen koşul şu anda zaten sağlanmış mı (uyanmak üzere)? */
static bool condition_ready(const System *s, const ThreadInfo *t)
{
    const Resource *res = &s->res[t->wait_buffer];

    switch (t->state) {
    case ST_WAIT_LOCK:
        return res->owner == NO_OWNER;
    case ST_WAIT_FULL:
        return !buffer_full(&res->buffer);
    case ST_WAIT_EMPTY:
        return !buffer_empty(&res->buffer);
    default:
        return true;
    }
}

/* Kilitlenmiş iş parçacıklarını dead[] içinde işaretler; sayısını döndürür. */
static int find_deadlocked(const System *s, bool dead[])
{
    bool progress[MAX_THREADS];
    bool changed = true;
    int count = 0;

    for (int i = 0; i < s->thr_count; i++) {
        const ThreadInfo *t = &s->thr[i];

        progress[i] = t->state == ST_RUNNING || t->abort_requested
                      || (t->state != ST_DONE && condition_ready(s, t));
    }
    while (changed) {
        changed = false;
        for (int i = 0; i < s->thr_count; i++) {
            for (int j = 0; j < s->thr_count && !progress[i]; j++) {
                if (progress[j] && can_unblock(s, i, j)) {
                    progress[i] = true;
                    changed = true;
                }
            }
        }
    }
    for (int i = 0; i < s->thr_count; i++) {
        dead[i] = !progress[i] && s->thr[i].state != ST_DONE;
        count += dead[i] ? 1 : 0;
    }
    return count;
}

/*
 * Kilitlenmiş küme içinde bir döngü bulur (derinlik öncelikli arama).
 * path[] içine döngünün düğümleri yazılır, uzunluğu döndürülür.
 */
static int dfs(const System *s, const bool dead[], int v, int color[],
               int stack[], int depth, int path[])
{
    color[v] = 1; /* yığında */
    stack[depth] = v;
    for (int u = 0; u < s->thr_count; u++) {
        if (!dead[u] || !can_unblock(s, v, u)) {
            continue;
        }
        if (color[u] == 1) { /* geri kenar: döngü bulundu */
            int start = depth;

            while (stack[start] != u) {
                start--;
            }
            memcpy(path, &stack[start],
                   (size_t)(depth - start + 1) * sizeof *path);
            return depth - start + 1;
        }
        if (color[u] == 0) {
            int len = dfs(s, dead, u, color, stack, depth + 1, path);

            if (len > 0) {
                return len;
            }
        }
    }
    color[v] = 2; /* tamamlandı */
    return 0;
}

static int find_cycle(const System *s, const bool dead[], int path[])
{
    int color[MAX_THREADS] = { 0 };
    int stack[MAX_THREADS];

    for (int i = 0; i < s->thr_count; i++) {
        if (dead[i] && color[i] == 0) {
            int len = dfs(s, dead, i, color, stack, 0, path);

            if (len > 0) {
                return len;
            }
        }
    }
    return 0;
}

/* İş parçacığının ne beklediğini kısa metin olarak verir. */
static const char *reason(const ThreadInfo *t)
{
    return t->state == ST_WAIT_LOCK   ? "kilidi"
           : t->state == ST_WAIT_FULL ? "dolu"
                                      : "boş";
}

/* Algılanan kilitlenmeyi kullanıcıya ayrıntılı olarak gösterir. */
static void report(const System *s, const bool dead[], const int cycle[],
                   int len)
{
    char line[1024];
    size_t n = 0;

    log_alert("*** KİLİTLENME (DEADLOCK) ALGILANDI ***");

    /* 1) Döngüsel bekleme */
    if (len > 0) {
        for (int k = 0; k < len && n < sizeof line; k++) {
            const ThreadInfo *t = &s->thr[cycle[k]];

            n += (size_t)snprintf(line + n, sizeof line - n,
                                  "%s -[%s %s]-> ", t->cfg->name,
                                  s->res[t->wait_buffer].name, reason(t));
        }
        log_alert("  Döngüsel bekleme: %s%s", line,
                  s->thr[cycle[0]].cfg->name);
    }

    /* 2) Bloke iş parçacıkları (kaynak tahsis grafiğinin kenarları) */
    for (int i = 0; i < s->thr_count; i++) {
        const ThreadInfo *t = &s->thr[i];
        char held[256] = "";
        size_t h = 0;

        if (!dead[i]) {
            continue;
        }
        for (int r = 0; r < s->res_count; r++) {
            if (s->res[r].owner == i && h < sizeof held) {
                h += (size_t)snprintf(held + h, sizeof held - h, " %s",
                                      s->res[r].name);
            }
        }
        log_alert("  Bloke: %-5s bekliyor: %s (%s)  tutuyor:%s", t->cfg->name,
                  s->res[t->wait_buffer].name, reason(t),
                  held[0] != '\0' ? held : " -");
    }

    /* 3) Kaynak çekişmesi */
    for (int r = 0; r < s->res_count; r++) {
        const Resource *res = &s->res[r];
        int waiters = 0;

        for (int i = 0; i < s->thr_count; i++) {
            waiters += s->thr[i].state != ST_RUNNING
                               && s->thr[i].state != ST_DONE
                               && s->thr[i].wait_buffer == r
                           ? 1
                           : 0;
        }
        log_alert("  Çekişme: %s sahibi=%s bekleyen=%d doluluk=%d/%d",
                  res->name,
                  res->owner == NO_OWNER ? "-" : s->thr[res->owner].cfg->name,
                  waiters, res->buffer.count, res->buffer.capacity);
    }
}

/* İş parçacığı herhangi bir tampon kilidi tutuyor mu? */
static bool holds_lock(const System *s, int id)
{
    for (int r = 0; r < s->res_count; r++) {
        if (s->res[r].owner == id) {
            return true;
        }
    }
    return false;
}

/*
 * Aday kümeden kurban seçer. Öncelik: kilit tutan (vazgeçmesi döngüyü kırar),
 * sonra yazmak için bekleyen. Eşit öncelikte en az kurban edilmiş olan
 * seçilir; aksi halde hep aynı taraf kurban olur ve kurban edilen taraf hiç ilerleyemez (starvation).
 */
static int choose_victim(const System *s, const int cand[], int n)
{
    int best = cand[0], best_rank = -1;

    for (int k = 0; k < n; k++) {
        const ThreadInfo *t = &s->thr[cand[k]];
        int rank = holds_lock(s, cand[k]) ? 2 : t->state == ST_WAIT_FULL ? 1 : 0;

        if (rank > best_rank
            || (rank == best_rank
                && t->stats.aborts < s->thr[best].stats.aborts)) {
            best = cand[k];
            best_rank = rank;
        }
    }
    return best;
}

/* Kurbanı işaretleyip uyandırır. */
static void recover(System *s, int victim)
{
    ThreadInfo *t = &s->thr[victim];
    Resource *res = &s->res[t->wait_buffer];

    t->abort_requested = true;
    t->stats.aborts++;
    log_alert("  Kurtarma: %s vazgeçiriliyor; kilitlerini bırakacak.",
              t->cfg->name);
    pthread_cond_broadcast(&res->lock_free);
    pthread_cond_broadcast(&res->not_full);
    pthread_cond_broadcast(&res->not_empty);
}

/* Tek bir denetim turu. guard kilidi altında tutarlı görüntü üzerinde çalışır. */
static void check_once(Monitor *m, bool previous[], bool reported[])
{
    System *s = m->sys;
    bool dead[MAX_THREADS] = { false };
    int cycle[MAX_THREADS];
    size_t bytes = (size_t)s->thr_count * sizeof dead[0];
    int count, len;

    pthread_mutex_lock(&s->guard);
    if (atomic_load(&s->stop)) {
        pthread_mutex_unlock(&s->guard);
        return;
    }
    m->checks++;
    count = find_deadlocked(s, dead);

    /*
     * Küme hâlâ büyüyor olabilir; art arda iki turda aynı kalınca bildirilir.
     * Aynı kalıcı kilitlenme ikinci kez sayılmaz.
     */
    if (count > 0 && memcmp(dead, previous, bytes) == 0
        && memcmp(dead, reported, bytes) != 0) {
        len = find_cycle(s, dead, cycle);
        m->detected++;
        if (m->first_at < 0) {
            m->first_at = (double)(now_us() - m->start_us) / 1e6;
        }
        report(s, dead, cycle, len);
        if (m->cfg->recovery) {
            int cand[MAX_THREADS];
            int n = 0;

            if (len > 0) {
                memcpy(cand, cycle, (size_t)len * sizeof *cand);
                n = len;
            } else {
                for (int i = 0; i < s->thr_count; i++) {
                    if (dead[i]) {
                        cand[n++] = i;
                    }
                }
            }
            recover(s, choose_victim(s, cand, n));
            m->recovered++;
            memset(dead, 0, sizeof dead); /* bir sonraki olay yeni sayılır */
            memset(reported, 0, bytes);
        } else {
            memcpy(reported, dead, bytes);
        }
    }
    memcpy(previous, dead, bytes);
    pthread_mutex_unlock(&s->guard);
}

static void *monitor_main(void *arg)
{
    Monitor *m = arg;
    bool previous[MAX_THREADS] = { false };
    bool reported[MAX_THREADS] = { false };

    while (!atomic_load(&m->sys->stop)) {
        sleep_ms(m->cfg->check_ms, &m->sys->stop);
        check_once(m, previous, reported);
    }
    return NULL;
}

int monitor_start(Monitor *m, System *s, const Config *cfg)
{
    memset(m, 0, sizeof *m);
    m->sys = s;
    m->cfg = cfg;
    m->first_at = -1.0;
    m->start_us = now_us();
    return pthread_create(&m->thread, NULL, monitor_main, m) == 0 ? 0 : -1;
}

void monitor_join(Monitor *m)
{
    pthread_join(m->thread, NULL);
}
