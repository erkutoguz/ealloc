#define _DEFAULT_SOURCE
#include "ealloc.h"

#include <unistd.h>
#include <stdint.h>
#include <errno.h>

union header {
	struct {
		size_t size;
		unsigned is_free;
		union header *next;
	} s;
	max_align_t _align;
};
typedef union header header_t;

static header_t *head, *tail;

static size_t round_16(size_t sz)
{
	size_t align = _Alignof(max_align_t);
	if (sz % align == 0) {
		return sz;
	}
	size_t remain = sz % align;

	return sz + (align - remain);
}

void *ealloc(size_t sz)
{
	if (!sz) {
		return NULL;
	}

	if (sz > INTPTR_MAX - (sizeof(header_t) + _Alignof(max_align_t) - 1)) {
		errno = ENOMEM;
		return NULL;
	}

	header_t *header;

	size_t rounded_sz = round_16(sz);
	size_t tot_sz = sizeof(header_t) + rounded_sz;

	header = (header_t *)sbrk(tot_sz);
	if (header == (void *)-1) {
		return NULL;
	}

	header->s.size = rounded_sz;
	header->s.is_free = 0;
	header->s.next = NULL;

	if (!head) {
		head = header;
		tail = head;
	} else {
		tail->s.next = header;
		tail = header;
	}

	return (void *)(header + 1);
}

void efree(void *p)
{
	if (p == NULL)
		return;

	header_t *header = (header_t *)p - 1;
	header->s.is_free = 1;
}
