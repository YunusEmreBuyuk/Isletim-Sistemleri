/*
 * metrics.c - Verim, bekleme ve bloke süreleri, CPU kullanımı ve kilitlenme
 * sıklığını hesaplar.
 *
 * Verim: yalnızca saf tüketicilerin aldığı (sistemden çıkan) öğe / saniye.
 * Aktarma hızı: tüm tamponlardan alınan öğe / saniye.
 */
#include "metrics.h"

#include <stdio.h>
#include <sys/resource.h>

#include "logger.h"

/* İşlemin kullandığı toplam CPU süresi (kullanıcı + çekirdek), saniye. */
static double cpu_seconds(void)
{
    struct rusage u;

    if (getrusage(RUSAGE_SELF, &u) != 0) {
        return 0.0;
    }
    return (double)(u.ru_utime.tv_sec + u.ru_stime.tv_sec)
           + (double)(u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6;
}

/* Sıfıra bölmeyi önleyen bölme. */
static double ratio(double a, double b)
{
    return b > 0 ? a / b : 0.0;
}

int metrics_report(System *s, const Monitor *m, double seconds,
                   const char *name, const char *csv_path)
{
    long produced = 0, finished = 0, taken = 0, dropped = 0, blocks = 0;
    long puts = 0, takes = 0, remaining = 0, contended = 0, requests = 0;
    double lock_w = 0, full_w = 0, empty_w = 0, item_w = 0;
    double blocked_ms, cpu = cpu_seconds();
    bool consistent;

    log_alert("=============== PERFORMANS ÖZETİ: %s ===============", name);
    log_alert("Süre: %.2f sn", seconds);
    log_alert("%-6s %8s %8s %7s %11s %11s %11s %6s", "İplik", "üretti",
              "tüketti", "bloke#", "kilit(ms)", "dolu(ms)", "boş(ms)",
              "kurban");
    for (int i = 0; i < s->thr_count; i++) {
        const ThreadInfo *t = &s->thr[i];
        const ThreadStats *st = &t->stats;

        log_alert("%-5s %8ld %8ld %7ld %10.1f %10.1f %10.1f %6ld",
                  t->cfg->name, st->produced, st->consumed, st->blocks,
                  st->lock_wait_us / 1e3, st->full_wait_us / 1e3,
                  st->empty_wait_us / 1e3, st->aborts);
        if (t->cfg->src == NO_BUFFER) {
            produced += st->produced;
        }
        if (t->cfg->dst == NO_BUFFER) {
            finished += st->consumed;
        }
        taken += st->consumed;
        dropped += st->dropped;
        blocks += st->blocks;
        lock_w += st->lock_wait_us / 1e3;
        full_w += st->full_wait_us / 1e3;
        empty_w += st->empty_wait_us / 1e3;
    }

    log_alert("%-6s %9s %9s %14s %14s %10s", "Tampon", "eklenen", "alınan",
              "ort.bekl.(ms)", "ort.doluluk", "çekişme%");
    for (int r = 0; r < s->res_count; r++) {
        const Resource *res = &s->res[r];

        log_alert("%-6s %8ld %8ld %13.3f %9.2f/%-3d %8.2f", res->name,
                  res->puts, res->takes,
                  ratio(res->item_wait_us / 1e3, (double)res->takes),
                  ratio((double)res->occupancy_area / 1e6, seconds),
                  res->buffer.capacity,
                  100.0 * ratio((double)res->contended,
                                (double)res->requests));
        puts += res->puts;
        takes += res->takes;
        remaining += res->buffer.count;
        item_w += res->item_wait_us / 1e3;
        contended += res->contended;
        requests += res->requests;
    }

    blocked_ms = ratio(lock_w + full_w + empty_w, s->thr_count);
    consistent = puts - takes == remaining;

    log_alert("Üretilen (üreticiler)      : %ld", produced);
    log_alert("Tamamlanan (saf tüketici)  : %ld", finished);
    log_alert("Verim                      : %.2f öğe/sn",
              ratio((double)finished, seconds));
    log_alert("Aktarma hızı               : %.2f öğe/sn",
              ratio((double)taken, seconds));
    log_alert("Ort. öğe bekleme süresi    : %.3f ms",
              ratio(item_w, (double)takes));
    log_alert("Ort. bloke süresi/iplik    : %.1f ms (sürenin %%%.1f'i)",
              blocked_ms, ratio(blocked_ms, seconds * 10.0));
    log_alert("Bloke olma sayısı          : %ld", blocks);
    log_alert("CPU kullanımı              : %.2f sn (%%%.1f)", cpu,
              100.0 * ratio(cpu, seconds));
    log_alert("Kilitlenme sayısı          : %ld (%.2f /dk), kurtarma: %ld",
              m->detected, ratio(m->detected * 60.0, seconds), m->recovered);
    if (m->first_at >= 0) {
        log_alert("İlk kilitlenme             : %.3f sn", m->first_at);
    }
    log_alert("Tutarlılık denetimi        : %s (eklenen %ld - alınan %ld = "
              "kalan %ld; atılan %ld)",
              consistent ? "BAŞARILI" : "BAŞARISIZ", puts, takes, remaining,
              dropped);

    if (csv_path != NULL) {
        FILE *f = fopen(csv_path, "a");

        if (f == NULL) {
            perror(csv_path);
        } else {
            fprintf(f,
                    "%s,%.2f,%ld,%ld,%.2f,%.2f,%.3f,%.1f,%.1f,%.1f,%.1f,"
                    "%.2f,%.2f,%ld,%.2f,%.3f,%ld\n",
                    name, seconds, produced, finished,
                    ratio((double)finished, seconds),
                    ratio((double)taken, seconds), ratio(item_w, (double)takes),
                    blocked_ms, ratio(lock_w, s->thr_count),
                    ratio(full_w, s->thr_count), ratio(empty_w, s->thr_count),
                    100.0 * ratio(cpu, seconds),
                    100.0 * ratio((double)contended, (double)requests),
                    m->detected, ratio(m->detected * 60.0, seconds),
                    m->first_at, dropped);
            fclose(f);
        }
    }
    return consistent ? 0 : -1;
}
