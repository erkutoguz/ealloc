#include "ealloc.h"

void *malloc(size_t sz)
{
	return ealloc(sz);
}

void free(void *p)
{
	efree(p);
}

void *calloc(size_t nmemb, size_t sz)
{
	return ecalloc(nmemb, sz);
}

void *realloc(void *p, size_t sz)
{
	return erealloc(p, sz);
}
