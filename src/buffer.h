/*
 * buffer.h - Dairesel dizi ile gerçekleştirilen sınırlı tampon (FIFO).
 *
 * Bu modül kendi başına kilit KULLANMAZ; her çağrı, sync.c içindeki ilgili
 * tampon kilidi tutulurken yapılır. Böylece veri yapısı ile senkronizasyon
 * birbirinden ayrılmış olur.
 */
#ifndef BUFFER_H
#define BUFFER_H

#include <stdbool.h>
#include <stdint.h>

/* Tamponda tutulan öğe. */
typedef struct {
    long value;           /* üretilen tamsayı                          */
    uint64_t enqueued_us; /* eklenme anı (bekleme süresi ölçümü için)  */
} Item;

typedef struct {
    Item *items;
    int capacity;
    int count;
    int head; /* sıradaki çıkarılacak öğe */
} Buffer;

int buffer_init(Buffer *b, int capacity); /* 0: başarılı, -1: bellek yok */
void buffer_destroy(Buffer *b);
bool buffer_full(const Buffer *b);
bool buffer_empty(const Buffer *b);
bool buffer_put(Buffer *b, Item item);    /* doluysa false */
bool buffer_take(Buffer *b, Item *item);  /* boşsa false   */

#endif /* BUFFER_H */
