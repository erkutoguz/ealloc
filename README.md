# ealloc

A small heap allocator written in C to learn how `malloc`, `free`, `calloc` and `realloc` work. It uses `sbrk` to manage the heap and an explicit free list to reuse freed blocks.

## Building

Requires GCC and make on Linux.

```sh
make test
make tsan
make bench
```

The first target runs the allocator tests with AddressSanitizer and UBSan, the second runs the multithreaded test with ThreadSanitizer, and the last benchmarks first-fit and best-fit without sanitizers.

## Usage

The interface is declared in `ealloc.h`:

```c
void *ealloc(size_t size);
void efree(void *ptr);
void *ecalloc(size_t nmemb, size_t size);
void *erealloc(void *ptr, size_t size);
```

It can also be loaded in place of the standard allocator using `LD_PRELOAD`:

```sh
make libealloc.so
LD_PRELOAD="$PWD/libealloc.so" ./program
```

## How it works

- Heap blocks are kept in a doubly linked list. Free blocks have a separate LIFO list, with its pointers stored in the free payload.
- First-fit is used by default. Best-fit can be selected at compile time with `-DFIT=FIT_BEST`.
- Large free blocks are split when reused, and adjacent free blocks are coalesced.
- Free blocks of at least 4096 bytes at the end of the heap can be returned using `sbrk`.
- Allocations are aligned to `max_align_t`. A global mutex protects heap and free list updates.
- `efree` checks for invalid pointers and double frees using block metadata.

## Benchmark

100 million random allocation/free operations, 64 slots, allocation sizes of 1–4096 bytes, compiled with `-O2`.

Results from the explicit free list benchmark (seed 19):

| | Time | Heap utilization |
| --- | ---: | ---: |
| First-fit | 7.0 s | 79.8% |
| Best-fit | 8.5 s | 86.4% |

Utilization is measured as peak live payload divided by peak heap growth. Best-fit used memory more efficiently in these runs, while first-fit was faster.

## Limitations

- Uses `sbrk` only, no `mmap` for large allocations.
- A single mutex is shared by all threads.
- Growing an allocation with `erealloc` always allocates a new block and copies the old contents.

This is a learning project, not a production allocator.
