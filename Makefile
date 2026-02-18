CC = gcc
CFLAGS = -Wall -g -Wextra -std=c99 -Wno-unused-parameter
LDFLAGS = -lm

.PHONY: all clean

all: server subscriber

server: server.c hashmap.h
	$(CC) $(CFLAGS) server.c -o server $(LDFLAGS)

subscriber: subscriber.c hashmap.h
	$(CC) $(CFLAGS) subscriber.c -o subscriber $(LDFLAGS)

clean:
	rm -f server subscriber