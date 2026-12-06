CC	= gcc
COMMON	= -std=c11 -Wall -Wextra -Wpedantic -pthread
CFLAGS	= $(COMMON) -O0 -g -fsanitize=address,undefined
LDFLAGS	= -fsanitize=address,undefined -pthread

BIN	= test_alloc
OBJS	= ealloc.o test_alloc.o

.PHONY: all test tsan bench clean

all: $(BIN)

test: $(BIN)
	./$(BIN)

$(BIN): $(OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

%.o: %.c ealloc.h
	$(CC) $(CFLAGS) -c $< -o $@

test_thread: ealloc.c test_thread.c ealloc.h
	$(CC) $(COMMON) -O1 -g -fsanitize=thread ealloc.c test_thread.c -o $@

tsan: test_thread
	./test_thread

bench_first: ealloc.c bench.c ealloc.h
	$(CC) $(COMMON) -O2 ealloc.c bench.c -o $@

bench_best: ealloc.c bench.c ealloc.h
	$(CC) $(COMMON) -O2 -DFIT=FIT_BEST ealloc.c bench.c -o $@

bench: bench_first bench_best
	./bench_first
	./bench_best

libealloc.so: ealloc.c preload.c ealloc.h
	$(CC) $(COMMON) -O2 -fPIC -shared ealloc.c preload.c -o $@

clean:
	rm -f *.o $(BIN) test_thread bench_first bench_best libealloc.so
