CC = gcc
CFLAGS = -Wall -Wextra
TARGET = calc
LIBS = add sub mul div sqrt square sin cos
PLUGINS = $(addprefix plugins/,$(addsuffix .so,$(LIBS)))

all: $(TARGET) $(PLUGINS)

$(TARGET): main.o
	$(CC) main.o -o $(TARGET) -ldl

main.o: main.c plugin.h
	$(CC) $(CFLAGS) -c main.c -o main.o

plugins/%.so: %.c
	mkdir -p plugins
	$(CC) $(CFLAGS) -fPIC -shared $< -o $@ -lm

clean:
	rm -rf main.o $(TARGET) plugins

rebuild: clean all

run: all
	./$(TARGET)

.PHONY: all clean rebuild run
