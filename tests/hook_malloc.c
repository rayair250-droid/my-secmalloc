#include <stddef.h>
#define _GNU_SOURCE
#include <alloca.h>
#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

void my_log(char* fmt, ...) {
    va_list ap;
    va_list final_ap;

    va_start(ap, fmt);
    va_copy(final_ap, ap);

    size_t sz_buf = vsnprintf(NULL, 0, fmt, ap);
    char *buf = alloca(sz_buf + 1);
    vsnprintf(buf, sz_buf + 1, fmt, final_ap);

    write(2, buf, sz_buf);
}

void* malloc(size_t size) {
    (void) size;

    my_log("Malloc de %d\n", size);

    void *(*m)(size_t) = dlsym(RTLD_NEXT, "malloc");

    void *p = m(size);
    my_log("Return %p : meta %lx\n", p, (size_t) *((size_t*) p) - 1);

    return p;
}
