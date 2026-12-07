CC		= gcc
CFLAGS	= -g -Wall -Wextra -Werror 

all: main.c cmd_line_args_parser.c scsp_ring_buffer.c hash_map.c
	$(CC) $(CFLAGS) main.c cmd_line_args_parser.c parse_msgs_thread.c scsp_ring_buffer.c hash_map.c -lmosquitto -lcjson -o iot_monitor

clean:
	-rm iot_monitor
