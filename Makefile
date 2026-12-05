CC	= gcc
CFLAGS	= -std=c11 -O0 -g -Wall -Wextra -Wpedantic -fsanitize=address,undefined
LDFLAGS	= -fsanitize=address,undefined

SRCS	= ealloc.c test_alloc.c
OBJS	= $(SRCS:%.c=%.o)
BIN	= test_alloc

.PHONY: all clean

all: $(BIN)

$(BIN): $(OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

%.o: %.c ealloc.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf *.o $(BIN)


