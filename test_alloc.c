#define _DEFAULT_SOURCE
#include "ealloc.h"

#include <assert.h>
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static void test_zero(void)
{
	assert(ealloc(0) == NULL);
	printf("zero: ok\n");
}

static void test_align(void)
{
	size_t sizes[] = { 1, 10, 15, 16, 17, 31, 100 };
	size_t n = sizeof(sizes) / sizeof(sizes[0]);

	for (size_t i = 0; i < n; i++) {
		void *p = ealloc(sizes[i]);
		assert(p);
		assert((uintptr_t)p % _Alignof(max_align_t) == 0);
	}
	printf("align: ok\n");
}

static void test_overlap(void)
{
	size_t sizes[] = { 10, 1, 33, 64, 7 };
	unsigned char *p[5];

	for (int i = 0; i < 5; i++) {
		p[i] = ealloc(sizes[i]);
		assert(p[i]);
		memset(p[i], 0xa0 + i, sizes[i]);
	}

	for (int i = 0; i < 5; i++) {
		for (size_t j = 0; j < sizes[i]; j++)
			assert(p[i][j] == 0xa0 + i);
	}
	printf("overlap: ok\n");
}

static void test_too_big(void)
{
	size_t sizes[] = { SIZE_MAX, SIZE_MAX - 20, SIZE_MAX / 2 + 100,
			   INTPTR_MAX - 46 };
	size_t n = sizeof(sizes) / sizeof(sizes[0]);

	for (size_t i = 0; i < n; i++) {
		errno = 0;
		assert(ealloc(sizes[i]) == NULL);
		assert(errno == ENOMEM);
	}
	printf("too big: ok\n");
}

static void test_free(void)
{
	efree(NULL);

	char *p = ealloc(10);
	assert(p);
	memset(p, 0xff, 10);
	efree(p);

	char *q = ealloc(10);
	assert(q == p);
	efree(q);

	printf("free: ok\n");
}

static void test_split(void)
{
	char *guard = ealloc(1024);
	assert(guard);
	char *big = ealloc(1024);
	assert(big);
	efree(big);

	char *a = ealloc(32);
	char *b = ealloc(32);
	assert(a == big);
	assert(b == a + 32 + 32);

	efree(a);
	efree(b);
	printf("split: ok\n");
}

static void test_merge(void)
{
	char *guard = ealloc(2048);
	assert(guard);
	char *a = ealloc(2048);
	char *b = ealloc(2048);
	assert(a && b);
	efree(b);
	efree(a);

	char *c = ealloc(2048 + 32 + 2048);
	assert(c == a);

	efree(c);
	printf("merge: ok\n");
}

static void test_merge_prev(void)
{
	char *guard = ealloc(4096);
	assert(guard);
	char *a = ealloc(4096);
	char *b = ealloc(4096);
	assert(a && b);
	efree(a);
	efree(b);

	char *c = ealloc(4096 + 32 + 4096);
	assert(c == a);

	efree(c);
	printf("merge prev: ok\n");
}

static void test_shrink(void)
{
	char *before = sbrk(0);
	char *a = ealloc(8192);
	assert(a);
	efree(a);
	assert(sbrk(0) == before);

	char *b = ealloc(8192);
	assert(b);
	assert((char *)sbrk(0) > before);
	memset(b, 0xff, 8192);

	efree(b);
	printf("shrink: ok\n");
}

static void test_foreign_align(void)
{
	sbrk(3);
	char *a = ealloc(2048);
	char *b = ealloc(2048);
	assert(a && b);
	assert((uintptr_t)a % _Alignof(max_align_t) == 0);
	assert((uintptr_t)b % _Alignof(max_align_t) == 0);
	assert(b == a + 2048 + 32);

	efree(b);
	efree(a);
	printf("foreign align: ok\n");
}

static void test_foreign_shrink(void)
{
	char *a = ealloc(8192);
	assert(a);
	sbrk(16);
	char *end = sbrk(0);

	efree(a);
	assert(sbrk(0) == end);
	printf("foreign shrink: ok\n");
}

static void test_calloc(void)
{
	assert(ecalloc(0, 8) == NULL);
	assert(ecalloc(8, 0) == NULL);

	errno = 0;
	assert(ecalloc(SIZE_MAX / 2, 4) == NULL);
	assert(errno == ENOMEM);

	char *guard = ealloc(256);
	assert(guard);
	char *old = ealloc(256);
	assert(old);
	memset(old, 0xff, 256);
	efree(old);

	unsigned char *p = ecalloc(16, 16);
	assert(p == (unsigned char *)old);
	for (int i = 0; i < 256; i++)
		assert(p[i] == 0);

	efree(p);
	printf("calloc: ok\n");
}

static void test_realloc(void)
{
	char *p = erealloc(NULL, 64);
	assert(p);
	efree(p);

	char *guard = ealloc(256);
	assert(guard);
	char *a = ealloc(256);
	assert(a);
	memset(a, 0xab, 256);

	char *b = erealloc(a, 1024);
	assert(b);
	for (int i = 0; i < 256; i++)
		assert((unsigned char)b[i] == 0xab);

	char *c = erealloc(b, 64);
	assert(c == b);
	for (int i = 0; i < 64; i++)
		assert((unsigned char)c[i] == 0xab);

	errno = 0;
	assert(erealloc(c, SIZE_MAX) == NULL);
	assert(errno == ENOMEM);
	assert((unsigned char)c[0] == 0xab);

	assert(erealloc(c, 0) == NULL);
	printf("realloc: ok\n");
}

static void test_realloc_merge(void)
{
	char *guard = ealloc(1024);
	assert(guard);
	char *a = ealloc(1024);
	char *b = ealloc(512);
	char *guard2 = ealloc(64);
	assert(a && b && guard2);
	efree(b);

	char *c = erealloc(a, 64);
	assert(c == a);

	char *d = ealloc(1024 - 64 - 32 + 32 + 512);
	assert(d == a + 64 + 32);

	efree(d);
	efree(c);
	efree(guard2);
	printf("realloc merge: ok\n");
}

static int aborts(void (*fn)(void))
{
	pid_t pid = fork();
	assert(pid >= 0);
	if (pid == 0) {
		close(STDERR_FILENO);
		fn();
		_exit(0);
	}

	int st;
	waitpid(pid, &st, 0);
	return WIFSIGNALED(st) && WTERMSIG(st) == SIGABRT;
}

static void free_twice(void)
{
	char *p = ealloc(64);
	efree(p);
	efree(p);
}

static void free_merged(void)
{
	char *a = ealloc(64);
	char *b = ealloc(64);
	efree(b);
	efree(a);
	efree(b);
}

static void free_inside(void)
{
	char *p = ealloc(64);
	efree(p + 8);
}

static void free_stack(void)
{
	int x;
	efree(&x);
}

static void free_shrunk(void)
{
	char *p = ealloc(16384);
	efree(p);
	efree(p);
}

static void free_valid(void)
{
	char *a = ealloc(64);
	char *b = ealloc(64);
	efree(a);
	efree(b);
}

static void test_bad_free(void)
{
	assert(aborts(free_twice));
	assert(aborts(free_merged));
	assert(aborts(free_inside));
	assert(aborts(free_stack));
	assert(aborts(free_shrunk));
	assert(!aborts(free_valid));
	printf("bad free: ok\n");
}

int main(void)
{
	test_zero();
	test_align();
	test_overlap();
	test_too_big();
	test_free();
	test_split();
	test_merge();
	test_merge_prev();
	test_shrink();
	test_foreign_align();
	test_foreign_shrink();
	test_calloc();
	test_realloc();
	test_realloc_merge();
	test_bad_free();
	return 0;
}
