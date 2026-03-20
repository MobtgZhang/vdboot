# tests/Makefile - Build and run vdboot unit tests
#
# These tests compile on a regular Linux host without gnu-efi.
# They test pure-logic functions (memory, string, byte-order, config parser).

CC		= gcc
CFLAGS		= -Wall -Wextra -Werror -std=gnu11 -g -O0 \
		  -I. -fshort-wchar
LDFLAGS		=

TARGET		= test_runner

SRCS		= test_main.c \
		  test_mem.c \
		  test_string.c \
		  test_byteorder.c \
		  test_config.c \
		  test_error.c

OBJS		= $(SRCS:.c=.o)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	@echo ""
	@./$(TARGET)
	@echo ""

clean:
	rm -f $(OBJS) $(TARGET)

# Dependencies
test_main.o: test_main.c test_framework.h
test_mem.o: test_mem.c test_framework.h host_types.h
test_string.o: test_string.c test_framework.h host_types.h
test_byteorder.o: test_byteorder.c test_framework.h host_types.h
test_config.o: test_config.c test_framework.h host_types.h
test_error.o: test_error.c test_framework.h host_types.h
