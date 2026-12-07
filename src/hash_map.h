#ifndef hash_map_h
#define hash_map_h

#include <stdatomic.h>

#define DEVICE_NAME_LEN

typedef struct {
    int count;
    int capacity;
    struct Device_data *devices;
} Device_summary_hashmap;

struct Device_data {
    char name[64];
    int alert_count;
    int correct_message_count;
    time_t last_received_msg_timestamp;
};

void init_hash_map(Device_summary_hashmap *map);
void hash_map_entry_add(Device_summary_hashmap *map, struct Device_data *dev_to_add);
struct Device_data *hash_map_find_entry(Device_summary_hashmap *map, const char *key);
void free_hash_map(Device_summary_hashmap *map);
void print_device_summary_hashmap(Device_summary_hashmap *map);

#endif
