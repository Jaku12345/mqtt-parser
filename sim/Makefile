CC      = gcc
CFLAGS  = -g 

all: sim_pub.c
	$(CC) $(CFLAGS) sim_pub.c -lmosquitto -lcjson -o sim_pub 
clean:
	-rm sim_pub
