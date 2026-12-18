CFLAGS=-Wall -Wextra -O2
all: server client
server: server.c rawecho_common.h
	gcc $(CFLAGS) -o $@ $<
client: client.c rawecho_common.h
	gcc $(CFLAGS) -o $@ $<
clean:
	rm -f server client
