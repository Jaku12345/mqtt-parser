#ifndef cmd_line_args_parser_h
#define cmd_line_args_parser_h

struct Cmd_line_args {
    int port;
    char host[64];
    char file_name[64];
    bool is_file_provided;
    double temperature;
    double humidity;
    int battery;
};

int parse_cmd_line_args(int argc, const char *argv[], struct Cmd_line_args *cmd_line_args);

#endif
