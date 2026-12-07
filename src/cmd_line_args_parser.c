#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "cmd_line_args_parser.h"

int parse_cmd_line_args(int argc, const char *argv[], struct Cmd_line_args *cmd_line_args) {
    if (argc >= 14) {
        printf("Too many arguments.\n");
        return -1;
    }

    // NOTE(Martynas): Defaults if no cmd-line arguments are passed in.
    int port = 1883;
    char host[64];
    strncpy(host, "localhost", strlen("localhost") + 1);
    char file_name[64];
    bool is_file_provided = false;
    double temperature = 30.0;
    double humidity = 80.0;
    int battery = 20;

    if (argc > 1) {
        if (strncmp("-h", argv[1], 3) == 0) {
            printf("Usage: ./iot_monitor -H [ip] -P [port] -o [file] -b [battery] -t [temperature] -h [humidity]\n");
            return -1;
        }
        if (argc % 2 == 0) {
                printf("Incorrect usage.\n"); 
                printf("Usage: ./iot_monitor -H [ip] -P [port] -o [file] -b [battery] -t [temperature] -h [humidity]\n");
                return -1;
        }

        for (int i = 1; i < argc; i++) {
            if (strncmp("-H", argv[i], 3) == 0) {
                strncpy(host, argv[i+1], 64); 
                i++;
            } else if (strncmp("-P", argv[i], 3) == 0) {
                port = atoi(argv[i+1]);
                i++;
            } else if (strncmp("-o", argv[i], 3) == 0) {
                strncpy(file_name, argv[i+1], 64); 
                is_file_provided = true;
                i++;
            } else if (strncmp("-b", argv[i], 3) == 0) {
                battery = atoi(argv[i+1]);
                i++;
            } else if (strncmp("-t", argv[i], 3) == 0) {
                temperature = strtod(argv[i+1], NULL);
                i++;
            } else if (strncmp("-h", argv[i], 3) == 0) {
                humidity = strtod(argv[i+1], NULL);
                i++;
            } else {
                printf("Incorrect usage.\n"); 
                printf("Usage: ./iot_monitor -H [ip] -P [port] -o [file] -b [battery] -t [temperature] -h [humidity]\n");
                return -1;
            }
        }
    }
    
    cmd_line_args->port = port;
    strncpy(cmd_line_args->host, host, strlen(host) + 1);
    if (is_file_provided) {
        strncpy(cmd_line_args->file_name, file_name, strlen(file_name) + 1);
    } 
    cmd_line_args->is_file_provided = is_file_provided;
    cmd_line_args->temperature = temperature;
    cmd_line_args->humidity = humidity;
    cmd_line_args->battery = battery;

    return 0;
}
