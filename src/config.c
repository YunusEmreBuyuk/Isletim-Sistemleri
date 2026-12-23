/*
 * config.c - Yapılandırma dosyası iki geçişte okunur. Birinci geçişte
 * tamponlar ve genel ayarlar, ikinci geçişte iş parçacıkları işlenir;
 * böylece satırların sırası önemli olmaz.
 */
#include "config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/utils.h"

#define LINE_LEN 256

/* Adı verilen tamponun dizinini, yoksa NO_BUFFER döndürür. */
static int find_buffer(const Config *cfg, const char *name)
{
    for (int i = 0; i < cfg->buffer_count; i++) {
        if (strcmp(cfg->buffers[i].name, name) == 0) {
            return i;
        }
    }
    return NO_BUFFER;
}

/* İş parçacığını adıyla bulur; yoksa -1. */
static int find_thread(const Config *cfg, const char *name)
{
    for (int i = 0; i < cfg->thread_count; i++) {
        if (strcmp(cfg->threads[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

/* Ad yalnızca harf, rakam ve alt çizgiden oluşabilir. */
static bool valid_name(const char *s)
{
    size_t n = strlen(s);

    if (n == 0 || n >= NAME_LEN) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (!isalnum((unsigned char)s[i]) && s[i] != '_') {
            return false;
        }
    }
    return true;
}

/* Pozitif (veya allow_zero ise sıfır) bir tamsayıyı güvenle okur. */
static bool parse_number(const char *s, bool allow_zero, long *out)
{
    char *end;
    long v = strtol(s, &end, 10);

    if (end == s || *end != '\0' || v < (allow_zero ? 0 : 1) || v > 1000000) {
        return false;
    }
    *out = v;
    return true;
}

/* "A[22]" biçimindeki tampon tanımını işler. */
static int parse_buffer(Config *cfg, char *line)
{
    char *open = strchr(line, '[');
    char *close = strchr(line, ']');
    BufferConfig *b;
    long size;

    if (close == NULL || close < open || close[1] != '\0') {
        return -1;
    }
    *open = '\0';
    *close = '\0';
    if (!valid_name(trim(line)) || !parse_number(trim(open + 1), false, &size)
        || find_buffer(cfg, trim(line)) != NO_BUFFER
        || cfg->buffer_count >= MAX_BUFFERS) {
        return -1;
    }
    b = &cfg->buffers[cfg->buffer_count++];
    snprintf(b->name, NAME_LEN, "%s", trim(line));
    b->size = (int)size;
    return 0;
}

/* "P1>A", "A>C1" ya da "B>C3>A" biçimindeki bağlantıyı işler. */
static int parse_link(Config *cfg, char *line)
{
    char *part[3];
    int n = 0;
    ThreadConfig *t;
    const char *name;
    int src = NO_BUFFER;
    int dst = NO_BUFFER;

    for (char *p = line; p != NULL && n < 3; n++) {
        char *gt = strchr(p, '>');

        if (gt != NULL) {
            *gt = '\0';
        }
        part[n] = trim(p);
        p = gt != NULL ? gt + 1 : NULL;
        if (n == 2 && p != NULL) {
            return -1; /* üçten fazla parça */
        }
    }

    if (n == 3) { /* kaynak > iş parçacığı > hedef */
        src = find_buffer(cfg, part[0]);
        dst = find_buffer(cfg, part[2]);
        name = part[1];
        if (src == NO_BUFFER || dst == NO_BUFFER || src == dst) {
            return -1;
        }
    } else if (find_buffer(cfg, part[0]) != NO_BUFFER) { /* tüketici */
        src = find_buffer(cfg, part[0]);
        name = part[1];
    } else { /* üretici */
        name = part[0];
        dst = find_buffer(cfg, part[1]);
        if (dst == NO_BUFFER) {
            return -1;
        }
    }

    if (!valid_name(name) || find_buffer(cfg, name) != NO_BUFFER
        || find_thread(cfg, name) >= 0 || cfg->thread_count >= MAX_THREADS) {
        return -1;
    }
    t = &cfg->threads[cfg->thread_count++];
    snprintf(t->name, NAME_LEN, "%s", name);
    t->src = src;
    t->dst = dst;
    t->interval_ms = 0;
    return 0;
}

/* "anahtar:değer" satırlarını (genel ayar ya da zamanlama) işler. */
static int parse_setting(Config *cfg, char *line, int pass)
{
    char *colon = strchr(line, ':');
    char *key, *value;
    long v;
    int idx;

    *colon = '\0';
    key = trim(line);
    value = trim(colon + 1);

    if (strcmp(key, "lock") == 0) {
        if (strcmp(value, "nested") != 0 && strcmp(value, "safe") != 0) {
            return -1;
        }
        cfg->nested_locks = value[0] == 'n';
    } else if (strcmp(key, "recovery") == 0) {
        if (strcmp(value, "on") != 0 && strcmp(value, "off") != 0) {
            return -1;
        }
        cfg->recovery = strcmp(value, "on") == 0;
    } else if (strcmp(key, "t") == 0) {
        return parse_number(value, false, &cfg->duration_s) ? 0 : -1;
    } else if (strcmp(key, "check") == 0) {
        return parse_number(value, false, &cfg->check_ms) ? 0 : -1;
    } else if (strcmp(key, "delay") == 0) {
        return parse_number(value, true, &cfg->delay_ms) ? 0 : -1;
    } else if (pass == 2) { /* iş parçacığı zamanlaması */
        idx = find_thread(cfg, key);
        if (idx < 0 || !parse_number(value, false, &v)) {
            return -1;
        }
        cfg->threads[idx].interval_ms = v;
    }
    return 0;
}

/* Tüm satırlar okunduktan sonra yapılandırmayı bir bütün olarak denetler. */
static int validate(const Config *cfg)
{
    if (cfg->duration_s <= 0) {
        fprintf(stderr, "Yapılandırma hatası: çalışma süresi (t:) yok.\n");
        return -1;
    }
    if (cfg->thread_count < 3) {
        fprintf(stderr, "Yapılandırma hatası: en az 3 iş parçacığı gerekli.\n");
        return -1;
    }
    for (int i = 0; i < cfg->thread_count; i++) {
        if (cfg->threads[i].interval_ms <= 0) {
            fprintf(stderr, "Yapılandırma hatası: %s için süre tanımsız.\n",
                    cfg->threads[i].name);
            return -1;
        }
    }
    /* Kullanılan her tamponun hem yazarı hem okuru olmalıdır. */
    for (int b = 0; b < cfg->buffer_count; b++) {
        bool writer = false, reader = false;

        for (int i = 0; i < cfg->thread_count; i++) {
            writer = writer || cfg->threads[i].dst == b;
            reader = reader || cfg->threads[i].src == b;
        }
        if (writer != reader) {
            fprintf(stderr, "Yapılandırma hatası: %s tamponunun %s yok.\n",
                    cfg->buffers[b].name, writer ? "tüketicisi" : "üreticisi");
            return -1;
        }
    }
    return 0;
}

int config_load(const char *path, Config *cfg)
{
    char line[LINE_LEN];
    FILE *f = fopen(path, "r");

    if (f == NULL) {
        perror(path);
        return -1;
    }
    memset(cfg, 0, sizeof *cfg);
    cfg->recovery = true;
    cfg->check_ms = 20;
    cfg->delay_ms = 1;

    for (int pass = 1; pass <= 2; pass++) {
        int line_no = 0;

        rewind(f);
        while (fgets(line, sizeof line, f) != NULL) {
            char *comment = strstr(line, "//");
            char *s;
            int rc = 0;

            line_no++;
            if (comment != NULL) {
                *comment = '\0';
            }
            s = trim(line);
            if (*s == '\0') {
                continue;
            }
            if (strchr(s, '[') != NULL) {
                rc = pass == 1 ? parse_buffer(cfg, s) : 0;
            } else if (strchr(s, '>') != NULL) {
                rc = pass == 2 ? parse_link(cfg, s) : 0;
            } else if (strchr(s, ':') != NULL) {
                rc = parse_setting(cfg, s, pass);
            } else {
                rc = -1;
            }
            if (rc != 0) {
                fprintf(stderr, "%s:%d: geçersiz satır.\n", path, line_no);
                fclose(f);
                return -1;
            }
        }
    }
    fclose(f);
    return validate(cfg);
}
