all: shm_posix
shm_posix: shm_posix.c
	gcc -Wall -Wextra -O2 -o $@ $< -lrt -pthread
clean:
	rm -f shm_posix
