#ifndef scsp_ringbuffer_h
#define scsp_ringbuffer_h

#include <stdatomic.h>

#define RING_BUFF_CAP 256
#define MESSAGE_SIZE 256

struct Message {
    int len;
    char payload[MESSAGE_SIZE];
};

typedef struct {
    struct Message msgs[RING_BUFF_CAP];
    __attribute__((aligned(64))) atomic_uint head;
    __attribute__((aligned(64))) atomic_uint tail;
    unsigned int mask;
} Scsp_ring_buffer;

void ring_buffer_init(Scsp_ring_buffer *scsp);
bool ring_buffer_push(Scsp_ring_buffer *scsp, struct Message *msg);
bool ring_buffer_pop(Scsp_ring_buffer *scsp, struct Message *msg);

#endif
