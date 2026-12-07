#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <poll.h>
#include <signal.h>

#include <mosquitto.h>
#include <cjson/cJSON.h>

#include "cmd_line_args_parser.h"
#include "scsp_ring_buffer.h"
#include "hash_map.h"
#include "parse_msgs_thread.h"

bool terminate_prog = false;

struct Mosq_callback_args {
    Scsp_ring_buffer *ring_buffer;
    Device_summary_hashmap *dev_summary_hashmap;
};

void signal_handler(__attribute__((unused)) int signal) {
    terminate_prog = true;
}

void on_disconnect(__attribute__((unused)) struct mosquitto *mosq, void *data, __attribute__((unused)) int return_code) {
        /* NOTE(Martynas): I tried to place the reconnection logic inside the on_disconnect() callback function, 
           rather than in the main for loop, but that does not work. The starter code of the mosq_loop_read() does 
           something initially before the handler, and it probably corrupts some state data. */

        struct Mosq_callback_args *mosq_callback_args = (struct Mosq_callback_args *)data;

        print_device_summary_hashmap(mosq_callback_args->dev_summary_hashmap);

        // NOTE(Martynas): Clear the dev_summary_hashmap, to be ready for new connections summary data.
        free_hash_map(mosq_callback_args->dev_summary_hashmap);
        init_hash_map(mosq_callback_args->dev_summary_hashmap);
}

void on_connect(__attribute__((unused)) struct mosquitto *mosq, __attribute__((unused)) void *data, __attribute__((unused)) int rc) {
    printf("Successfully connected to the MQTT broker.\n");
}

void on_message(__attribute__((unused)) struct mosquitto *mosq, void *data, const struct mosquitto_message *mosq_msg) {
    struct Mosq_callback_args *mosq_callback_args = (struct Mosq_callback_args *)data;
    struct Message msg;

    //NOTE(Martynas): Message max size is set to 256, for bigger messages, change MESSAGE_SIZE in scsp_ringbuffer.h 
    strncpy(msg.payload, (char *)mosq_msg->payload, 256);
    msg.len = mosq_msg->payloadlen;

    bool is_success = ring_buffer_push(mosq_callback_args->ring_buffer, &msg); 
    while (!is_success) {
        is_success = ring_buffer_push(mosq_callback_args->ring_buffer, &msg); 
    }
}

int main(int argc, const char *argv[]) {
    struct Cmd_line_args cmd_line_args;
    if (parse_cmd_line_args(argc, argv, &cmd_line_args) == -1) {
        return 0;
    }

    if (mosquitto_lib_init() != MOSQ_ERR_SUCCESS) {
        printf("Failed to init mosquitto lib.\n");
        return 0;
    }

    /* NOTE(Martynas): the single producer single consumer ring_buff is used to store messages sent by the MQTT broker
       and parse by the parse_msgs_thread. */
    Scsp_ring_buffer ring_buff;
    ring_buffer_init(&ring_buff);

    /* NOTE(Martynas): after a SIGINT is received or a MQTT broker disconnects, a summary of all device is displayed 
       using a hashmap. The hashmap speeds up devices retrievals when searching which device needs to be updated 
       on each message in the parse_msgs_thread. */
    Device_summary_hashmap dev_summary_hashmap;
    init_hash_map(&dev_summary_hashmap);
    dev_summary_hashmap.count = 0;

    struct Mosq_callback_args mosq_callback_args;
    mosq_callback_args.ring_buffer = &ring_buff;
    mosq_callback_args.dev_summary_hashmap = &dev_summary_hashmap;

    struct mosquitto *mosq =  mosquitto_new(NULL, true, &mosq_callback_args);

    int mosq_conn = mosquitto_connect(mosq, cmd_line_args.host, cmd_line_args.port, 10);
    while (MOSQ_ERR_SUCCESS != mosq_conn) {
        printf("Failed to connect to the MQTT broker. Retrying in 3 secs.\n");
        sleep(3);
        mosq_conn = mosquitto_connect(mosq, cmd_line_args.host, cmd_line_args.port, 10);
    } 

    mosquitto_connect_callback_set(mosq, &on_connect);
    mosquitto_message_callback_set(mosq, &on_message);
    mosquitto_disconnect_callback_set(mosq, &on_disconnect);

    int mosq_subs = mosquitto_subscribe(mosq, NULL, "iot/devices/+/telemetry", 1);
    while (mosq_subs != MOSQ_ERR_SUCCESS) {
        printf("Error subscribing to topics. Retrying in 3 secs.\n");
        sleep(3); 
        mosq_subs = mosquitto_subscribe(mosq, NULL, "iot/devices/+/telemetry", 1);
    }

    int mosq_soc = mosquitto_socket(mosq);
    while (mosq_soc == -1) {
        printf("Failed to retrieve mosquitto socket. Retrying in 3 secs.\n"); 
        sleep(3);
        mosq_soc = mosquitto_socket(mosq);
    }

    signal(SIGINT, &signal_handler);

    /* From "mosquitto.h": 
       "If you are managing your own threads and do not use this function you will experience crashes due to race conditions."
       mosquitto_threaded_set(mosq, true);
       NOTE(Martynas): the problem with this function is that on_message callbacks do not get called anymore after
       a successful reconnection, regardless where and how the reconnection logic is written. */ 
    struct Parse_msgs_thread_args thread_args;
    thread_args.ring_buffer = &ring_buff;
    thread_args.dev_summary_hashmap = &dev_summary_hashmap;
    if (cmd_line_args.is_file_provided) {
        strncpy(thread_args.file_name, cmd_line_args.file_name, 64);
        thread_args.is_file_provided = true;
    } else {
        thread_args.is_file_provided = false;
    }
    thread_args.mosq = mosq;
    thread_args.temp = cmd_line_args.temperature;
    thread_args.battery = cmd_line_args.battery;
    thread_args.humidity = cmd_line_args.humidity;
    thread_args.end_parse_thread = 0;

    pthread_t pid;
    pthread_create(&pid, NULL, &parse_msgs_thread, (void *)&thread_args);

    struct pollfd pdfs;
    pdfs.fd = mosq_soc;
    pdfs.events = POLLIN | POLLOUT;

    for (;;) {
        int return_code = poll(&pdfs, 1, -1);

        // NOTE(Martynas): Handle mosq_soc fd ready for reads.
        if (return_code & POLLIN) {
            int mosq_loop_read = mosquitto_loop_read(mosq, 1);
            if (mosq_loop_read == MOSQ_ERR_NOMEM) {
                printf("Out of memory error occurred, terminating.\n");
                terminate_prog = true;
            } else if (mosq_loop_read == MOSQ_ERR_NO_CONN) {
                mosq_conn = mosquitto_connect(mosq, cmd_line_args.host, cmd_line_args.port, 10);
                if (MOSQ_ERR_SUCCESS != mosq_conn) {
                    printf("Failed to connect to the MQTT broker. Retrying in 3 secs.\n");
                    sleep(3);
                } else if (MOSQ_ERR_SUCCESS == mosq_conn) {
                    mosq_subs = mosquitto_subscribe(mosq, NULL, "iot/devices/+/telemetry", 1);
                    if (mosq_subs != MOSQ_ERR_SUCCESS) {
                        printf("Error subscribing to topics. Retrying in 3 secs.\n");
                        sleep(3); 
                    }
                }
            } else if (mosq_loop_read == MOSQ_ERR_CONN_LOST) {
                printf("The connection to the broker was lost.\n");
            }  
        } 

        // NOTE(Martynas): Handle mosq_soc fd ready for writes.
        if (return_code & POLLOUT) {
            int mosq_loop_write = mosquitto_loop_write(mosq, 1);
            if (mosq_loop_write == MOSQ_ERR_NOMEM) {
                printf("Out of memory error occurred, terminating.\n");
                terminate_prog = true;
            } else if (mosq_loop_write == MOSQ_ERR_NO_CONN) {
                mosq_conn = mosquitto_connect(mosq, cmd_line_args.host, cmd_line_args.port, 10);
                if (MOSQ_ERR_SUCCESS != mosq_conn) {
                    printf("Failed to connect to the MQTT broker. Retrying in 3 secs.\n");
                    sleep(3);
                }  else if (MOSQ_ERR_SUCCESS == mosq_conn) {
                    mosq_subs = mosquitto_subscribe(mosq, NULL, "iot/devices/+/telemetry", 1);
                    if (mosq_subs != MOSQ_ERR_SUCCESS) {
                        printf("Error subscribing to topics. Retrying in 3 secs.\n");
                        sleep(3); 
                    }
                }
            } else if (mosq_loop_write == MOSQ_ERR_CONN_LOST) {
                printf("The connection to the broker was lost.\n");
            }  
        } 

        mosquitto_loop_misc(mosq);

        if (terminate_prog) {
            break;
        }
    }
    
    // NOTE(Martynas): Exit program routine. 
    printf("Stopping the iot monitor.\n");

    /* NOTE(Martynas): Store 1 to the end_parse_thread variable, to signal end to parse_msgs_thread. 
       Needed to avoid synchronisation issues with the device_summary_hashmap and to terminate 
       gracefully by releasing resources. */
    atomic_store_explicit(&thread_args.end_parse_thread, 1, memory_order_release);
    
    // NOTE(Martynas): Give parse_msgs_thread time to parse remaining messages in the ring_buffer if many are left.
    sleep(1);

    // NOTE(Martynas): Clean-up resources 
    mosquitto_destroy(mosq);
    mosquitto_lib_cleanup();
    pthread_cancel(pid);

    return 0;
}
