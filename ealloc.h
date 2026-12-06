#ifndef EALLOC_H
#define EALLOC_H

#include <stddef.h>

void *ealloc(size_t);
void efree(void *);
void *ecalloc(size_t, size_t);
void *erealloc(void *, size_t);

#endif
