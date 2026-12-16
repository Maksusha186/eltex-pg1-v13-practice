CC = gcc
CFLAGS = -Wall -Wextra
TARGET = phonebook
SRCS = main.c phonebook.c contact.c names.c address.c input.c list.c
OBJS = $(SRCS:.c=.o)
HDRS = $(wildcard *.h)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

rebuild: clean all

run: $(TARGET)
	./$(TARGET)

.PHONY: all clean rebuild run
