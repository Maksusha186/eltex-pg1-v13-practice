CFLAGS=-Wall -Wextra -O2
all: server client
server: server.c proto.h
	gcc $(CFLAGS) -o $@ $<
client: client.c proto.h
	gcc $(CFLAGS) -o $@ $<
clean:
	rm -f server client
