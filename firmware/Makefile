CC = gcc
CFLAGS = -Wall -Wextra -std=gnu99 -fPIC
LDFLAGS = -shared

# Directories
FIRMWARE_DIR = .
BUILD_DIR = build

# Source files
SOURCES = device.c main.c
OBJECTS = $(SOURCES:.c=.o)

# Targets
EXECUTABLE = device_cli
LIBRARY = libdevice.so

all: $(EXECUTABLE) $(LIBRARY)

$(EXECUTABLE): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^

$(LIBRARY): device.o
	$(CC) $(LDFLAGS) -o $@ $^

%.o: %.c device.h
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f $(OBJECTS) $(EXECUTABLE) $(LIBRARY)

.PHONY: all clean
