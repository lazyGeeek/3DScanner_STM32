#include "ring_buffer.h"

/* The indices run freely; size is a power of two, so (head - tail) is the count. */

void ring_init(ring_buffer* ring, uint8_t* storage, size_t size)
{
    ring->data = storage;
    ring->size = size;
    ring->head = 0u;
    ring->tail = 0u;
    ring->dropped = 0u;
}

size_t ring_count(const ring_buffer* ring)
{
    return ring->head - ring->tail;
}

size_t ring_space(const ring_buffer* ring)
{
    return ring->size - ring_count(ring);
}

bool ring_put(ring_buffer* ring, uint8_t byte)
{
    if (ring_space(ring) == 0u) {
        ++ring->dropped;
        return false;
    }
    ring->data[ring->head & (ring->size - 1u)] = byte;
    __asm volatile("" ::: "memory"); /* data before index */
    ++ring->head;
    return true;
}

bool ring_put_all(ring_buffer* ring, const uint8_t* data, size_t length)
{
    if (ring_space(ring) < length) {
        ++ring->dropped;
        return false;
    }
    size_t head = ring->head;
    for (size_t i = 0; i < length; ++i, ++head)
        ring->data[head & (ring->size - 1u)] = data[i];
    __asm volatile("" ::: "memory");
    ring->head = head;
    return true;
}

bool ring_get(ring_buffer* ring, uint8_t* byte)
{
    if (ring_count(ring) == 0u)
        return false;
    *byte = ring->data[ring->tail & (ring->size - 1u)];
    __asm volatile("" ::: "memory");
    ++ring->tail;
    return true;
}

size_t ring_peek_contiguous(const ring_buffer* ring, const uint8_t** data)
{
    const size_t count = ring_count(ring);
    const size_t offset = ring->tail & (ring->size - 1u);
    const size_t to_end = ring->size - offset;
    *data = &ring->data[offset];
    return count < to_end ? count : to_end;
}

void ring_skip(ring_buffer* ring, size_t count)
{
    __asm volatile("" ::: "memory");
    ring->tail += count;
}
