/*
 * consumer.h - Tüketici (ve aktarıcı) iş parçacığı.
 */
#ifndef CONSUMER_H
#define CONSUMER_H

#include "worker.h"

/* pthread giriş işlevi; arg bir Worker göstericisidir. */
void *consumer_main(void *arg);

#endif /* CONSUMER_H */
