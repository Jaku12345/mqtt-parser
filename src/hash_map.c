#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hash_map.h"

#define MAX_DEVICE_COUNT 4
#define MAP_MAX_LOAD 0.75

void init_hash_map(Device_summary_hashmap *map) {
    map->count = 0;
    map->capacity = MAX_DEVICE_COUNT;
    map->devices = calloc(MAX_DEVICE_COUNT, sizeof(struct Device_data));
    if (map->devices == NULL) {
        printf("Out of memory.\n");
        exit(1);
    }
}

// NOTE(Martynas): FNV-1a hash function.
static unsigned hash_string(const char *key, int len) {
    unsigned int hash = 2166136261u;

    for (int i = 0; i < len; i++) {
        hash ^= key[i];
        hash *= 16777619;
    }

    return hash;
}

static struct Device_data *hash_map_find_free_entry(Device_summary_hashmap *map, const char *key) {
    unsigned hash = hash_string(key, strlen(key));
    unsigned index = hash & (map->capacity - 1);
    
    for (;;) {
        struct Device_data *device = &(map->devices[index]);

        if (device->name[0] == 0 || strncmp(device->name, key, 64) == 0) {
            return device;
        }

        index = (index + 1) & (map->capacity - 1);
    }
}

void hash_map_entry_add(Device_summary_hashmap *map, struct Device_data *dev_to_add) {
    if (map->count + 1 > map->capacity * MAP_MAX_LOAD) {
        map->capacity *= 2;

        struct Device_data *rehash_arr = calloc(map->capacity, sizeof(struct Device_data));
        if (rehash_arr == NULL) {
            printf("Out of memory.\n");
            exit(1);
        }

        //NOTE(Martynas): handle rehashing once the count of elements exceed 75% of the capacity.
        for (int i = 0; i < (map->capacity >> 1); i++) {
            if (map->devices[i].name[0] != 0) {
                unsigned hash = hash_string(map->devices[i].name, strlen(map->devices[i].name));
                unsigned index = hash & (map->capacity - 1);

                for (;;) {
                    struct Device_data *slot_to_rehash = &(rehash_arr[index]);

                    if (rehash_arr[index].name[0] == 0) {
                        strncpy(slot_to_rehash->name, map->devices[i].name, 64);
                        slot_to_rehash->alert_count = map->devices[i].alert_count;
                        slot_to_rehash->correct_message_count = map->devices[i].correct_message_count;
                        slot_to_rehash->last_received_msg_timestamp = map->devices[i].last_received_msg_timestamp;
                        break;
                    }

                    index = (index + 1) & (map->capacity - 1);
                }
            } 
        }

        free(map->devices);
        map->devices = rehash_arr;
    }

    struct Device_data* entry = hash_map_find_free_entry(map, dev_to_add->name);

    if (strncmp(entry->name, dev_to_add->name, 64) != 0) {
        strncpy(entry->name, dev_to_add->name, 64);
        map->count++;
    }     
    entry->alert_count = dev_to_add->alert_count;
    entry->correct_message_count = dev_to_add->correct_message_count;
    entry->last_received_msg_timestamp = dev_to_add->last_received_msg_timestamp;
}

struct Device_data *hash_map_find_entry(Device_summary_hashmap *map, const char *key) {
    struct Device_data* dev = hash_map_find_free_entry(map, key);

    if (dev->name[0] == 0) return NULL;

    return dev;
}

void free_hash_map(Device_summary_hashmap *map) {
    free(map->devices);
}

void print_device_summary_hashmap(Device_summary_hashmap *map) {
    if (map->count == 0) {
        return;
    }

    printf("Device summary:\n");
    for (int i = 0; i < map->capacity; i++) {
        if (map->devices[i].name[0] != 0) {
            printf("Device: %s, alert count: %d, recieved message count: %d, last timestamp %ld\n", 
                    map->devices[i].name, map->devices[i].alert_count, map->devices[i].correct_message_count, 
                    map->devices[i].last_received_msg_timestamp);
        }
    }
}
