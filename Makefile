CC	= gcc
CFLAGS	= -std=c11 -O0 -g -Wall -Wextra -Wpedantic -pthread -fsanitize=address,undefined
LDFLAGS	= -fsanitize=address,undefined -pthread

SRCS	= ealloc.c test_alloc.c
OBJS	= $(SRCS:%.c=%.o)
BIN	= test_alloc

.PHONY: all clean tsan

all: $(BIN)

$(BIN): $(OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

%.o: %.c ealloc.h
	$(CC) $(CFLAGS) -c $< -o $@

tsan: ealloc.c test_thread.c ealloc.h
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Wpedantic -pthread \
		-fsanitize=thread ealloc.c test_thread.c -o test_thread
	./test_thread

bench: ealloc.c bench.c ealloc.h
	$(CC) -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread \
		ealloc.c bench.c -o bench
	./bench
	
clean:
	rm -rf *.o $(BIN) test_thread bench


