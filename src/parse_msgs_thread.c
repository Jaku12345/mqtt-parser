#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include <cjson/cJSON.h>
#include <mosquitto.h>

#include "parse_msgs_thread.h"
#include "hash_map.h"
#include "scsp_ring_buffer.h"

void *parse_msgs_thread(void *args) {
    struct Parse_msgs_thread_args *thread_args = (struct Parse_msgs_thread_args *)args;

    bool write_to_file = false;
    FILE *fptr = NULL;
    if (thread_args->is_file_provided) {
        fptr = fopen(thread_args->file_name, "a");
        if (fptr == NULL) {
            write_to_file = false;
        } else {
            write_to_file = true;
        }
    }

    for (;;) {
        struct Message msg;
        bool ringbuff_read = ring_buffer_pop(thread_args->ring_buffer, &msg);
        // NOTE(Martynas): ring buffer is empty.
        if(!ringbuff_read) {
            // NOTE(Martynas): check if main thread initiated program termination.
            unsigned end_thread = atomic_load_explicit(&thread_args->end_parse_thread, memory_order_acquire);
            if (end_thread) {
                if (fptr != NULL) {
                    fclose(fptr);
                } 
                print_device_summary_hashmap(thread_args->dev_summary_hashmap);
                free_hash_map(thread_args->dev_summary_hashmap);
                return NULL;
            }
            continue;
        }

        cJSON *json = cJSON_ParseWithLength(msg.payload, msg.len);

        cJSON *temp = cJSON_GetObjectItem(json, "temperature");
        cJSON *dev_id = cJSON_GetObjectItem(json, "device_id");
        cJSON *humidity = cJSON_GetObjectItem(json, "humidity");
        cJSON *battery = cJSON_GetObjectItem(json, "battery");
        cJSON *timestamp = cJSON_GetObjectItem(json, "timestamp");

        /* NOTE(Martynas): Atleast one json field is missing. */
        if (temp == NULL || dev_id == NULL || humidity == NULL || battery == NULL || timestamp == NULL) {
            printf("Incomplete message.\n");
            if (write_to_file) {
                fprintf(fptr, "Incomplete message.\n");
            }
            cJSON_Delete(json);
            continue;
        }

        /* NOTE(Martynas): Atleast one data field is of wrong type. */
        if (cJSON_IsNumber(temp) != true || cJSON_IsString(dev_id) != true || 
            cJSON_IsNumber(humidity) != true || cJSON_IsNumber(battery) != true || 
            cJSON_IsNumber(timestamp) != true) {
                printf("Atleast one of the message fields have a incorrect data type.\n");
                cJSON_Delete(json);
                continue;
        } 
        
        //NOTE(Martynas): Checking for alerts.
        double high_temperature = thread_args->temp;
        double high_humidity = thread_args->humidity;
        int low_battery = thread_args->battery;

        bool abnormal_sensor_value = false;

        if (temp->valuedouble > high_temperature) {
            abnormal_sensor_value = true;
            cJSON *root = cJSON_CreateObject();

            cJSON_AddStringToObject(root, "device_id", dev_id->valuestring);
            cJSON_AddStringToObject(root, "alert", "HIGH_TEMPERATURE");
            cJSON_AddNumberToObject(root, "value", temp->valuedouble);
            cJSON_AddNumberToObject(root, "timestamp", timestamp->valueint);

            char *payload = cJSON_Print(root);
            char device_id[64];
            sprintf(device_id, "iot/devices/%s/alert", dev_id->valuestring);
            mosquitto_publish(thread_args->mosq, NULL, device_id, strlen(payload), payload, 0, true);

            printf("WARNING: high temperature.\n");
            if(write_to_file) {
                fprintf(fptr, "WARNING: high temperature.\n");
            }

            free(payload);
            cJSON_Delete(root);
        }
        if (humidity->valuedouble > high_humidity) {
            abnormal_sensor_value = true;
            cJSON *root = cJSON_CreateObject();

            cJSON_AddStringToObject(root, "device_id", dev_id->valuestring);
            cJSON_AddStringToObject(root, "alert", "HIGH_HUMIDITY");
            cJSON_AddNumberToObject(root, "value", humidity->valuedouble);
            cJSON_AddNumberToObject(root, "timestamp", timestamp->valueint);

            char *payload = cJSON_Print(root);
            char device_id[64];
            sprintf(device_id, "iot/devices/%s/alert", dev_id->valuestring);
            mosquitto_publish(thread_args->mosq, NULL, device_id, strlen(payload), payload, 0, true);

            printf("WARNING: high humidity.\n");
            if(write_to_file) {
                fprintf(fptr, "WARNING: high humidity.\n");
            }

            free(payload);
            cJSON_Delete(root);
        }
        if (battery->valueint < low_battery) {
            abnormal_sensor_value = true;
            cJSON *root = cJSON_CreateObject();

            cJSON_AddStringToObject(root, "device_id", dev_id->valuestring);
            cJSON_AddStringToObject(root, "alert", "LOW_BATTERY");
            cJSON_AddNumberToObject(root, "value", (int )battery->valuedouble);
            cJSON_AddNumberToObject(root, "timestamp", timestamp->valueint);

            char *payload = cJSON_Print(root);
            char device_id[64];
            sprintf(device_id, "iot/devices/%s/alert", dev_id->valuestring);

            mosquitto_publish(thread_args->mosq, NULL, device_id, strlen(payload), payload, 0, true);

            printf("WARNING: low batery.\n");
            if(write_to_file) {
                fprintf(fptr, "WARNING: low battery.\n");
            }

            free(payload);
            cJSON_Delete(root);
        }

        // NOTE(Martynas): Calculate elapsed time only if the device has been connected before. 
        bool is_dev_connected_before = false;
        double elapsed_time = 0.0;

        time_t t;
        t = timestamp->valueint;
        struct tm ttm;
        ttm = *localtime(&t);

        //NOTE(Martynas): Retrieve the device from the Device_summary_hashmap if present.
        struct Device_data *device = hash_map_find_entry(thread_args->dev_summary_hashmap, dev_id->valuestring);
        if (device != NULL) {
            time_t t2;
            t2 = device->last_received_msg_timestamp;
            struct tm ttm2;
            ttm2 = *localtime(&t2);

            elapsed_time = ((ttm.tm_hour * 3600) + (ttm.tm_min * 60) + ttm.tm_sec) - ((ttm2.tm_hour * 3600) + (ttm2.tm_min * 60) + ttm2.tm_sec);
            is_dev_connected_before = true;
        }

        //NOTE(Martynas): Write telemetry data to stdout.
        char buff[256];
        sprintf(buff, "[%02d:%02d:%02d] Device: %s\n", ttm.tm_hour, ttm.tm_min, ttm.tm_sec, dev_id->valuestring);
        sprintf(buff + strlen(buff), "Temperature: %0.2f C\n", temp->valuedouble);
        sprintf(buff + strlen(buff), "Humidity: %0.2f %%\n", humidity->valuedouble);
        sprintf(buff + strlen(buff), "Battery: %d %%\n", battery->valueint);
        if (is_dev_connected_before) {
            sprintf(buff + strlen(buff), "Time elapsed since the last message: %0.2f sec.\n", elapsed_time);
        }
        sprintf(buff + strlen(buff), "\n");
        
        write(1, buff, strlen(buff));
        /* Write to a file if user specified one. */
        if (write_to_file) {
            fprintf(fptr, buff);
        }
        
        // NOTE(Martynas): Update summary of all known devices.
        if (device != NULL) {
            // NOTE(Martynas): Update a already connected device.
            if (abnormal_sensor_value) {
                device->alert_count++;
            }
            device->correct_message_count++;
            device->last_received_msg_timestamp = timestamp->valueint;
        } else {
            //NOTE(Martynas): Add a new device to the hashmap.
            struct Device_data dev_to_add;
            strncpy(dev_to_add.name, dev_id->valuestring, 64);
            if (abnormal_sensor_value) {
               dev_to_add.alert_count = 1;
            } else {
               dev_to_add.alert_count = 0;
            }
            dev_to_add.correct_message_count = 1;
            dev_to_add.last_received_msg_timestamp = timestamp->valueint;

            hash_map_entry_add(thread_args->dev_summary_hashmap, &dev_to_add); 
        }

        cJSON_Delete(json);
    }
}
