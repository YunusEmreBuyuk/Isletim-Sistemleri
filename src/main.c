/*
 * main.c - Programın giriş noktası: seçenekleri okur, iş parçacıklarını
 * başlatır, süre dolunca sistemi durdurur ve sonuçları raporlar.
 *
 * Kullanım: ./pc_sim <yapılandırma> [-q] [-l günlük] [-s sonuç.csv]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/utils.h"
#include "config.h"
#include "consumer.h"
#include "deadlock.h"
#include "logger.h"
#include "metrics.h"
#include "producer.h"
#include "sync.h"

/* Büyük yapılar yığın yerine statik bellekte tutulur. */
static Config config;
static System sys;
static Worker workers[MAX_THREADS];
static pthread_t threads[MAX_THREADS];

static void usage(const char *prog)
{
    fprintf(stderr,
            "Kullanım: %s <yapılandırma> [-q] [-l günlük] [-s sonuç.csv]\n"
            "  -q   ayrıntılı olayları ekrana basma (dosyaya yine yazılır)\n"
            "  -l   olay günlüğü dosyası\n"
            "  -s   sonuç satırının ekleneceği CSV dosyası\n",
            prog);
}

int main(int argc, char **argv)
{
    const char *config_path = NULL, *log_path = NULL, *csv_path = NULL;
    const char *name;
    bool quiet = false;
    int started = 0, status = EXIT_SUCCESS;
    Monitor monitor;
    uint64_t start;
    double seconds;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-q") == 0) {
            quiet = true;
        } else if (strcmp(argv[i], "-l") == 0 && i + 1 < argc) {
            log_path = argv[++i];
        } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            csv_path = argv[++i];
        } else if (argv[i][0] != '-' && config_path == NULL) {
            config_path = argv[i];
        } else {
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }
    if (config_path == NULL) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }
    if (config_load(config_path, &config) != 0
        || log_init(log_path, !quiet) != 0) {
        return EXIT_FAILURE;
    }
    if (sync_init(&sys, &config) != 0) {
        fprintf(stderr, "Senkronizasyon nesneleri oluşturulamadı.\n");
        return EXIT_FAILURE;
    }

    log_alert("Başlıyor: %s (%d iş parçacığı, %d tampon, %ld sn, kilit=%s, "
              "kurtarma=%s)",
              config_path, config.thread_count, config.buffer_count,
              config.duration_s, config.nested_locks ? "iç içe" : "güvenli",
              config.recovery ? "açık" : "kapalı");
    start = now_us();
    if (monitor_start(&monitor, &sys, &config) != 0) {
        fprintf(stderr, "İzleyici iş parçacığı başlatılamadı.\n");
        sync_destroy(&sys);
        return EXIT_FAILURE;
    }

    for (int i = 0; i < config.thread_count; i++, started++) {
        workers[i] = (Worker){ &sys, &config, &sys.thr[i] };
        if (pthread_create(&threads[i], NULL,
                           config.threads[i].src == NO_BUFFER ? producer_main
                                                              : consumer_main,
                           &workers[i]) != 0) {
            fprintf(stderr, "%s başlatılamadı.\n", config.threads[i].name);
            status = EXIT_FAILURE;
            break;
        }
    }

    if (status == EXIT_SUCCESS) {
        sleep_ms(config.duration_s * 1000, NULL);
    }
    seconds = (double)(now_us() - start) / 1e6;
    sync_shutdown(&sys);
    for (int i = 0; i < started; i++) {
        pthread_join(threads[i], NULL);
    }
    monitor_join(&monitor);

    /* Rapor adında yalnızca dosya adı kullanılır. */
    name = strrchr(config_path, '/');
    name = name != NULL ? name + 1 : config_path;
    if (status == EXIT_SUCCESS
        && metrics_report(&sys, &monitor, seconds, name, csv_path) != 0) {
        status = EXIT_FAILURE;
    }

    log_close();
    sync_destroy(&sys);
    return status;
}
