CC = gcc
CFLAGS = -Wall -Wextra -fPIC
LIB = liblist.so
TARGET = phonebook
SRCS = main.c phonebook.c contact.c names.c address.c input.c
OBJS = $(SRCS:.c=.o)
HDRS = $(wildcard *.h)

all: $(TARGET)

$(LIB): list.o
	$(CC) -shared list.o -o $@

$(TARGET): $(OBJS) $(LIB)
	$(CC) $(OBJS) -L. -llist -Wl,-rpath,'$$ORIGIN' -o $(TARGET)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) list.o $(LIB) $(TARGET)

rebuild: clean all

run: $(TARGET)
	./$(TARGET)

.PHONY: all clean rebuild run
