CC = gcc
CFLAGS = -Wall -Wextra
LDLIBS = -lm
TARGET = calc
SRCS = main.c calc.c
OBJS = $(SRCS:.c=.o)
HDRS = $(wildcard *.h)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDLIBS)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

rebuild: clean all

run: all
	./$(TARGET)

.PHONY: all clean rebuild run
