#define _DEFAULT_SOURCE
#include "ealloc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#include <errno.h>
#include <pthread.h>

#define SHRINK_THOLD 4096
#define MAX_REQ_SZ \
	(INTPTR_MAX - sizeof(header_t) + 2 * (_Alignof(max_align_t) - 1))

#define MAGIC_FREE 0xDEAD
#define MAGIC_USED 0xA110CA7E

#define FIT_FIRST 0
#define FIT_BEST 1

#ifndef FIT
#define FIT FIT_FIRST
#endif

union header {
	struct {
		size_t size;
		unsigned magic;
		union header *next;
		union header *prev;
	} s;
	max_align_t _align;
};
typedef union header header_t;

struct s_free_blocks {
	header_t *prev;
	header_t *next;
};
typedef struct s_free_blocks free_blocks;

static header_t *free_head;

static header_t *head, *tail;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static free_blocks *block(header_t *header)
{
	return (free_blocks *)(header + 1);
}

static void free_push(header_t *header)
{
	if (free_head)
		block(free_head)->prev = header;

	block(header)->next = free_head;
	block(header)->prev = NULL;
	free_head = header;
}

static void free_remove(header_t *header)
{
	header_t *prev = block(header)->prev;
	header_t *next = block(header)->next;

	if (prev) {
		block(prev)->next = next;
	} else {
		free_head = next;
	}
	if (next) {
		block(next)->prev = prev;
	}
}

static size_t round_16(size_t sz)
{
	size_t align = _Alignof(max_align_t);
	if (sz % align == 0) {
		return sz;
	}
	size_t remain = sz % align;

	return sz + (align - remain);
}

static header_t *first_fit(size_t rounded_sz)
{
	header_t *curr = free_head;
	while (curr) {
		if (curr->s.magic == MAGIC_FREE && curr->s.size >= rounded_sz) {
			return curr;
		}
		curr = block(curr)->next;
	}
	return NULL;
}

static header_t *best_fit(size_t rounded_sz)
{
	header_t *curr = free_head;
	header_t *best = NULL;

	while (curr) {
		if (curr->s.magic == MAGIC_FREE && curr->s.size >= rounded_sz) {
			if (!best || best->s.size > curr->s.size) {
				best = curr;
				if (best->s.size == rounded_sz) {
					return best;
				}
			}
		}
		curr = block(curr)->next;
	}
	return best;
}

static header_t *find_fit(size_t rounded_sz)
{
	switch (FIT) {
	case FIT_BEST:
		return best_fit(rounded_sz);
	default:
		return first_fit(rounded_sz);
	}
}

static void split_block(header_t *header, size_t rounded_sz)
{
	size_t old_sz = header->s.size;

	if (old_sz - rounded_sz >= sizeof(header_t) + _Alignof(max_align_t)) {
		header_t *next = header->s.next;
		header_t *new = (header_t *)((char *)(header + 1) + rounded_sz);

		header->s.size = rounded_sz;
		header->s.next = new;

		if (tail == header) {
			tail = new;
		}

		new->s.size = old_sz - rounded_sz - sizeof(header_t);
		new->s.magic = MAGIC_FREE;
		new->s.next = next;
		new->s.prev = header;
		free_push(new);
		if (next) {
			next->s.prev = new;
		}
	}
}

static void *block_end(header_t *header)
{
	return (void *)((char *)(header + 1) + header->s.size);
}

static void merge_blocks(header_t *header)
{
	if (header->s.magic != MAGIC_FREE)
		return;

	header_t *next = header->s.next;
	if (next && block_end(header) == next && next->s.magic == MAGIC_FREE) {
		header_t *next_next = next->s.next;
		header->s.size += next->s.size + sizeof(header_t);
		free_remove(next);
		next->s.magic = 0;
		header->s.next = next_next;

		if (next_next) {
			next_next->s.prev = header;
		}

		if (tail == next) {
			tail = header;
		}
	}
}

static void shrink(void)
{
	if (tail->s.magic != MAGIC_FREE || tail->s.size < SHRINK_THOLD)
		return;

	if (block_end(tail) != sbrk(0))
		return;

	header_t *last = tail;
	header_t *prev = last->s.prev;
	intptr_t len = (intptr_t)(sizeof(header_t) + last->s.size);

	free_remove(last);
	if (sbrk(-len) == (void *)-1) {
		free_push(last);
		return;
	}

	if (prev) {
		prev->s.next = NULL;
		tail = prev;
	} else {
		head = NULL;
		tail = NULL;
	}
}

static header_t *grow_heap(size_t sz)
{
	uintptr_t brk = (uintptr_t)sbrk(0);
	size_t pad = round_16(brk) - brk;

	char *p = sbrk((intptr_t)(pad + sz));
	if (p == (void *)-1) {
		return NULL;
	}

	if ((uintptr_t)p == brk)
		return (header_t *)(p + pad);

	p = sbrk((intptr_t)(sz + _Alignof(max_align_t) - 1));
	if (p == (void *)-1) {
		return NULL;
	}

	uintptr_t addr = (uintptr_t)p;
	return (header_t *)(p + (round_16(addr) - addr));
}

void *ealloc(size_t sz)
{
	if (!sz) {
		return NULL;
	}

	if (sz > MAX_REQ_SZ) {
		errno = ENOMEM;
		return NULL;
	}

	pthread_mutex_lock(&lock);
	header_t *header;

	size_t rounded_sz = round_16(sz);

	header = find_fit(rounded_sz);
	if (header) {
		free_remove(header);
		split_block(header, rounded_sz);
		header->s.magic = MAGIC_USED;
		pthread_mutex_unlock(&lock);
		return (void *)(header + 1);
	}

	size_t tot_sz = sizeof(header_t) + rounded_sz;

	header = grow_heap(tot_sz);
	if (!header) {
		pthread_mutex_unlock(&lock);
		return NULL;
	}
	header->s.size = rounded_sz;
	header->s.magic = MAGIC_USED;
	header->s.next = NULL;
	header->s.prev = NULL;

	if (!head) {
		head = header;
		tail = head;
	} else {
		tail->s.next = header;
		header->s.prev = tail;
		tail = header;
	}

	pthread_mutex_unlock(&lock);
	return (void *)(header + 1);
}

void efree(void *p)
{
	if (p == NULL)
		return;

	uintptr_t addr = (uintptr_t)p;
	pthread_mutex_lock(&lock);
	if (!head || addr < (uintptr_t)(head + 1) ||
	    addr >= (uintptr_t)block_end(tail) ||
	    addr % _Alignof(max_align_t) != 0) {
		fprintf(stderr, "efree: invalid pointer\n");
		abort();
	}

	header_t *header = (header_t *)p - 1;

	if (header->s.magic == MAGIC_FREE) {
		fprintf(stderr, "efree: double free detected\n");
		abort();
	}

	if (header->s.magic != MAGIC_USED) {
		fprintf(stderr, "efree: invalid pointer\n");
		abort();
	}

	free_push(header);
	header->s.magic = MAGIC_FREE;
	merge_blocks(header);
	if (header->s.prev)
		merge_blocks(header->s.prev);
	shrink();
	pthread_mutex_unlock(&lock);
}

void *ecalloc(size_t nmemb, size_t sz)
{
	if (sz != 0 && nmemb > SIZE_MAX / sz) {
		errno = ENOMEM;
		return NULL;
	}

	void *p = ealloc(sz * nmemb);
	if (!p)
		return NULL;

	memset(p, 0, nmemb * sz);
	return p;
}

void *erealloc(void *p, size_t sz)
{
	if (sz == 0) {
		efree(p);
		return NULL;
	}

	if (!p)
		return ealloc(sz);

	if (sz > MAX_REQ_SZ) {
		errno = ENOMEM;
		return NULL;
	}

	header_t *header = (header_t *)p - 1;
	size_t rounded_sz = round_16(sz);

	if (rounded_sz <= header->s.size) {
		pthread_mutex_lock(&lock);
		split_block(header, rounded_sz);
		if (header->s.next)
			merge_blocks(header->s.next);
		shrink();
		pthread_mutex_unlock(&lock);
		return header + 1;
	}

	void *new = ealloc(sz);
	if (!new)
		return NULL;

	char *dst = new;
	char *src = p;

	for (size_t i = 0; i < header->s.size; ++i) {
		dst[i] = src[i];
	}

	efree(p);
	return new;
}
