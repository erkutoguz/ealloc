#define _DEFAULT_SOURCE

#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ealloc.h"

#define TEST_CNT 100000000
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
	size_t sizes[N_SLOTS] = { 0 };
	size_t live = 0, peak_live = 0, peak_heap = 0;
	char *start = sbrk(0);

	unsigned seed = 19;
	double t1 = now();

	for (int i = 0; i < TEST_CNT; ++i) {
		int k = rand_r(&seed) % N_SLOTS;
		size_t n = 1 + rand_r(&seed) % MEM_BYTE;

		if (slot[k] == NULL) {
			slot[k] = ealloc(n);
			if (slot[k]) {
				memset(slot[k], 0, n);
				sizes[k] = n;
				live += n;
			}
		} else {
			efree(slot[k]);
			slot[k] = NULL;
			live -= sizes[k];
		}

		size_t heap = (char *)sbrk(0) - start;
		if (live > peak_live)
			peak_live = live;
		if (heap > peak_heap)
			peak_heap = heap;
	}

	double t2 = now();

	for (int i = 0; i < N_SLOTS; ++i) {
		if (slot[i]) {
			efree(slot[i]);
		}
	}

	printf("%d ops took %lf sec\n", TEST_CNT, (t2 - t1));
	printf("utilization: %.4f%%\n", 100.0 * peak_live / peak_heap);
}

int main(void)
{
	work();
	return 0;
}
