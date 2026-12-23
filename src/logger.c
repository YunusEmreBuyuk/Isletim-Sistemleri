/*
 * logger.c - Günlük modülü. Tek bir mutex, satırların birbirine
 * karışmasını önler.
 */
#include "logger.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>

#include "common/utils.h"

static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
static FILE *log_file = NULL;
static bool log_console = true;
static uint64_t log_start = 0;

int log_init(const char *path, bool console)
{
    log_console = console;
    log_start = now_us();
    if (path != NULL) {
        log_file = fopen(path, "w");
        if (log_file == NULL) {
            perror(path);
            return -1;
        }
    }
    return 0;
}

/* Zaman damgalı tek bir satırı verilen akışa yazar. */
static void write_line(FILE *out, double t, const char *fmt, va_list ap)
{
    fprintf(out, "[%9.4f] ", t);
    vfprintf(out, fmt, ap);
    fputc('\n', out);
}

/* log_event ve log_alert'in ortak gövdesi. */
static void log_write(bool to_console, const char *fmt, va_list ap)
{
    va_list copy;
    double t;

    pthread_mutex_lock(&log_mutex);
    t = (double)(now_us() - log_start) / 1e6;
    if (log_file != NULL) {
        va_copy(copy, ap);
        write_line(log_file, t, fmt, copy);
        va_end(copy);
    }
    if (to_console) {
        write_line(stdout, t, fmt, ap);
    }
    pthread_mutex_unlock(&log_mutex);
}

void log_event(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    log_write(log_console, fmt, ap);
    va_end(ap);
}

void log_alert(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    log_write(true, fmt, ap);
    va_end(ap);
}

void log_close(void)
{
    pthread_mutex_lock(&log_mutex);
    if (log_file != NULL) {
        fclose(log_file);
        log_file = NULL;
    }
    fflush(stdout);
    pthread_mutex_unlock(&log_mutex);
}
