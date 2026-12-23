/*
 * config.h - Yapılandırma dosyası ayrıştırıcısı.
 *
 * Desteklenen satırlar (// ile başlayan kısımlar yorumdur):
 *   A[22]        A tamponu, 22 öğelik
 *   t:20         çalışma süresi (saniye)
 *   P1>A         P1 üreticisi A tamponuna yazar
 *   A>C1         C1 tüketicisi A tamponundan okur
 *   B>C3>A       C3, B'den tüketir ve A'ya üretir
 *   P1:2         P1'in aralığı/süresi (milisaniye)
 * İsteğe bağlı ek ayarlar:
 *   lock:nested        aktarıcılar iki tampon kilidini iç içe alır
 *   lock:safe          (varsayılan) aynı anda en fazla bir kilit tutulur
 *   recovery:on|off    kilitlenme saptanınca kurtarma (varsayılan: on)
 *   check:20           kilitlenme denetim aralığı (ms)
 *   delay:1            iç içe kipte iki kilit arasındaki gecikme (ms)
 */
#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>

#define MAX_BUFFERS 8
#define MAX_THREADS 64
#define NAME_LEN 16
#define NO_BUFFER (-1)

/* Tek bir tamponun tanımı. */
typedef struct {
    char name[NAME_LEN];
    int size;
} BufferConfig;

/* Tek bir iş parçacığının tanımı. */
typedef struct {
    char name[NAME_LEN];
    int src;          /* okuduğu tampon; üreticide NO_BUFFER      */
    int dst;          /* yazdığı tampon; saf tüketicide NO_BUFFER */
    long interval_ms; /* üretim aralığı ya da tüketim süresi      */
} ThreadConfig;

/* Dosyanın tamamı. */
typedef struct {
    BufferConfig buffers[MAX_BUFFERS];
    ThreadConfig threads[MAX_THREADS];
    int buffer_count;
    int thread_count;
    long duration_s;
    bool nested_locks;
    bool recovery;
    long check_ms;
    long delay_ms;
} Config;

/*
 * Dosyayı okuyup cfg'yi doldurur ve tutarlılığını denetler.
 * Başarıda 0; hata varsa açıklamasını stderr'e yazıp -1 döndürür.
 */
int config_load(const char *path, Config *cfg);

#endif /* CONFIG_H */
