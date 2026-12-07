//NOTE: these should prob not repeat with main
#include <stdio.h>
#include <stdatomic.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <stdbool.h>

#include "scsp_ring_buffer.h"

#define RING_BUFF_CAP 256

void ring_buffer_init(Scsp_ring_buffer *scsp) {
    scsp->head = 0;
    scsp->tail = 0;
    scsp->mask = RING_BUFF_CAP - 1;
}

bool ring_buffer_push(Scsp_ring_buffer *scsp, struct Message *msg) {
    unsigned tail = atomic_load_explicit(&scsp->tail, memory_order_relaxed);

    unsigned head = atomic_load_explicit(&scsp->head, memory_order_acquire);
    unsigned next_tail_val = (tail + 1) & scsp->mask;
    if (next_tail_val == head) {
        //printf("buffer full\n");
        return false;
    }

    scsp->msgs[tail].len = msg->len;
    strncpy(scsp->msgs[tail].payload, msg->payload, 256);

    atomic_store_explicit(&scsp->tail, next_tail_val, memory_order_release);
    return true;
}

bool ring_buffer_pop(Scsp_ring_buffer *scsp, struct Message *msg) {
    unsigned head = atomic_load_explicit(&scsp->head, memory_order_relaxed);

    unsigned tail = atomic_load_explicit(&scsp->tail, memory_order_acquire);
    if (head == tail) {
        //printf("nothing to read\n");
        return false;
    }

    msg->len = scsp->msgs[head].len;
    strncpy(msg->payload, scsp->msgs[head].payload, 256);

    unsigned next_head_val = (head + 1) & scsp->mask;
    atomic_store_explicit(&scsp->head, next_head_val, memory_order_release);

    return true;
}
