/*
 * producer.h - Üretici iş parçacığı.
 */
#ifndef PRODUCER_H
#define PRODUCER_H

#include "worker.h"

/* pthread giriş işlevi; arg bir Worker göstericisidir. */
void *producer_main(void *arg);

#endif /* PRODUCER_H */
