#ifndef parse_msgs_thread_h
#define parse_msgs_thread_h

#include "scsp_ring_buffer.h"
#include "hash_map.h"

struct Parse_msgs_thread_args {
    Scsp_ring_buffer *ring_buffer;
    Device_summary_hashmap *dev_summary_hashmap;
    bool is_file_provided;
    char file_name[64];
    struct mosquitto *mosq;
    double temp;
    double humidity;
    int battery;
    atomic_int end_parse_thread;
};

void *parse_msgs_thread(void *args);

#endif
