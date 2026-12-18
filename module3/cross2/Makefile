CFLAGS=-Wall -Wextra -O2
all: taxi taxi_sp
taxi: taxi.c
	gcc $(CFLAGS) -o $@ $<

taxi_sp: taxi.c
	gcc $(CFLAGS) -DIPC_SOCKETPAIR -o $@ $<
clean:
	rm -f taxi taxi_sp
