// Cuenta las peticiones de memoria y los bytes que se piden, si el programa usa la de libc.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stddef.h>
static unsigned long nm, nr, na, by;
void *malloc(size_t n) { static void *(*f)(size_t); if (!f) f = dlsym(RTLD_NEXT, "malloc"); nm++; by += n; return f(n); }
void *realloc(void *p, size_t n) { static void *(*f)(void *, size_t); if (!f) f = dlsym(RTLD_NEXT, "realloc"); nr++; by += n; return f(p, n); }
void *aligned_alloc(size_t a, size_t n) { static void *(*f)(size_t, size_t); if (!f) f = dlsym(RTLD_NEXT, "aligned_alloc"); na++; by += n; return f(a, n); }
int posix_memalign(void **p, size_t a, size_t n) { static int (*f)(void **, size_t, size_t); if (!f) f = dlsym(RTLD_NEXT, "posix_memalign"); na++; by += n; return f(p, a, n); }
__attribute__((destructor)) static void fin(void) { fprintf(stderr, "malloc=%lu realloc=%lu aligned=%lu bytes=%lu\n", nm, nr, na, by); }
