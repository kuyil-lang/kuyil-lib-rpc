# RPC Utils Library Makefile
# Compatible with Makefile.libs structure

CC ?= gcc
CFLAGS ?= -Wall -Wextra -O2 -fPIC -std=c99
LDFLAGS = -shared
TARGET ?= ../../libs/libkylrpc.so

# Source files
SOURCES = rpc_utils.c rpc_kuyil_bridge.c
OBJECTS = $(SOURCES:.c=.o)
HEADERS = rpc_utils.h rpc_kuyil_bridge.h

# Installation directories
PREFIX = /usr/local
LIBDIR = $(PREFIX)/lib
INCLUDEDIR = $(PREFIX)/include

.PHONY: all clean install uninstall

all: $(TARGET)

# Build shared library
$(TARGET): $(OBJECTS)
	mkdir -p $(dir $(TARGET))
	$(CC) $(LDFLAGS) -o $@ $(OBJECTS)

# Compile object files
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# Install library and headers
install: $(TARGET)
	install -d $(LIBDIR)
	install -d $(INCLUDEDIR)
	install -m 644 $(TARGET) $(LIBDIR)
	install -m 644 $(HEADERS) $(INCLUDEDIR)
	ldconfig

# Uninstall library and headers
uninstall:
	rm -f $(LIBDIR)/libkylrpc.so
	rm -f $(INCLUDEDIR)/rpc_utils.h
	rm -f $(INCLUDEDIR)/rpc_kuyil_bridge.h
	ldconfig

# Clean build artifacts
clean:
	rm -f $(OBJECTS) $(TARGET) librpc_utils.so librpc.so *.so.1 *.so.1.0

# Debug build
debug: CFLAGS += -g -DDEBUG
debug: all
