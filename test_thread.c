#define _DEFAULT_SOURCE
#include "ealloc.h"

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NTHREADS 4
#define NSLOTS 64
#define ROUNDS 100000

static void check(unsigned char *p, size_t n, unsigned char c)
{
	for (size_t i = 0; i < n; i++)
		assert(p[i] == c);
}

static void *work(void *arg)
{
	unsigned seed = (unsigned)(size_t)arg;
	unsigned char c = (unsigned char)(size_t)arg;
	unsigned char *p[NSLOTS] = { 0 };
	size_t n[NSLOTS] = { 0 };

	for (int i = 0; i < ROUNDS; i++) {
		int k = rand_r(&seed) % NSLOTS;
		if (p[k]) {
			check(p[k], n[k], c);
			efree(p[k]);
			p[k] = NULL;
		} else {
			n[k] = 1 + rand_r(&seed) % 6000;
			p[k] = ealloc(n[k]);
			assert(p[k]);
			memset(p[k], c, n[k]);
		}
	}

	for (int k = 0; k < NSLOTS; k++) {
		if (p[k]) {
			check(p[k], n[k], c);
			efree(p[k]);
		}
	}
	return NULL;
}

int main(void)
{
	pthread_t t[NTHREADS];

	for (size_t i = 0; i < NTHREADS; i++)
		pthread_create(&t[i], NULL, work, (void *)(i + 1));
	for (int i = 0; i < NTHREADS; i++)
		pthread_join(t[i], NULL);

	printf("threads: ok\n");
	return 0;
}
