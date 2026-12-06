#define _DEFAULT_SOURCE

#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ealloc.h"

#define TEST_CNT 10000000
#define N_SLOTS 64
#define MEM_BYTE 4096

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void work(void)
{
	void *slot[N_SLOTS] = { 0 };
	unsigned seed = 19;
	double t1 = now();

	for (int i = 0; i < TEST_CNT; ++i) {
		int k = rand_r(&seed) % N_SLOTS;
		size_t n = 1 + rand_r(&seed) % MEM_BYTE;

		if (slot[k] == NULL) {
			slot[k] = ealloc(n);
			if (slot[k])
				memset(slot[k], 0, n);
		} else {
			efree(slot[k]);
			slot[k] = NULL;
		}
	}

	double t2 = now();

	for (int i = 0; i < N_SLOTS; ++i) {
		if (slot[i]) {
			efree(slot[i]);
		}
	}

	printf("%d ops took %lf sec\n", TEST_CNT, (t2 - t1));
}

int main(void)
{
	work();
	return 0;
}
