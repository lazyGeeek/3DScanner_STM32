/*
 * Single-producer, single-consumer byte queue: one side may be an interrupt.
 */
#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct ring_buffer {
    uint8_t* data;
    size_t size; /* a power of two */
    volatile size_t head; /* written by the producer */
    volatile size_t tail; /* written by the consumer */
    volatile uint32_t dropped;
} ring_buffer;

void ring_init(ring_buffer* ring, uint8_t* storage, size_t size);
size_t ring_count(const ring_buffer* ring);
size_t ring_space(const ring_buffer* ring);

/* Producer side. ring_put_all stores everything or nothing. */
bool ring_put(ring_buffer* ring, uint8_t byte);
bool ring_put_all(ring_buffer* ring, const uint8_t* data, size_t length);

/* Consumer side. */
bool ring_get(ring_buffer* ring, uint8_t* byte);

/* The longest run of queued bytes that is contiguous in memory. */
size_t ring_peek_contiguous(const ring_buffer* ring, const uint8_t** data);
void ring_skip(ring_buffer* ring, size_t count);

#endif /* RING_BUFFER_H */
