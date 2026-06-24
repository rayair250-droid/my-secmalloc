#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <stdarg.h>
#include "my_secmalloc.h"

// init des pools mémoire (meta/data)
struct metadata_t *meta_pool = 0;
size_t meta_nb = 0;
size_t meta_size = 0;

void *data_pool = 0;
size_t data_size = 0;

int file_log = 2; // stderr par défaut

// log formaté (stderr ou fichier)
void my_log(char* fmt, ...) {
    va_list ap, final_ap;
    va_start(ap, fmt);
    va_copy(final_ap, ap);

    size_t sz_buf = vsnprintf(NULL, 0, fmt, ap);
    char *buf = alloca(sz_buf + 1);
    vsnprintf(buf, sz_buf + 1, fmt, final_ap);

    write(2, buf, sz_buf);
}

// init du fichier log si env présent
void init_log() {
    char *out = getenv("MSM_OUTPUT");
    if (out != NULL) {
        file_log = open(out, O_CREAT | O_WRONLY | O_APPEND, 0);
    }
}

// réserve 64 Go pour meta, remap en 1 Go utilisable
void init_metapool() {
    void *reserved = mmap(NULL,
        64l << 30,
        PROT_NONE,
        MAP_ANONYMOUS | MAP_PRIVATE | MAP_NORESERVE,
        -1, 0
    );
    meta_size = 4096;
    meta_pool = (struct metadata_t*) mremap(reserved, 1 << 30, meta_size, 0);
    mprotect(meta_pool, meta_size, PROT_READ | PROT_WRITE);
    memset(meta_pool, 0, meta_size);
    meta_nb += 1;
}

// même principe pour la data
void init_datapool() {
    void *reserved = mmap(NULL,
        64l << 30,
        PROT_NONE,
        MAP_ANONYMOUS | MAP_PRIVATE | MAP_NORESERVE,
        -1, 0
    );
    data_size = 4096;
    data_pool = (struct metadata_t*) mremap(reserved, 64l << 30, data_size, 0);
    mprotect(data_pool, data_size, PROT_READ | PROT_WRITE);
    memset(data_pool, 0, data_size);
}

// init complet malloc perso
void init_my_secmalloc() {
    my_log("[*] Initializing MY_SEC_MALLOC\n");
    init_log();
    init_metapool();
    init_datapool();
    assign_meta_block_to_data_as_free(0, data_pool, data_size);
    my_log("[+] Meta: %p\n[+] Data: %p\n", meta_pool, data_pool);
}

// setup bloc libre initial
void assign_meta_block_to_data_as_free(size_t idx, void *ptr, size_t size) {
    meta_pool[idx].flag = FREE;
    meta_pool[idx].data = ptr;
    meta_pool[idx].size = size;
    meta_pool[idx].datasize = size;
    meta_pool[idx].csize = 0;
}

// découpe un bloc en deux : alloc + free
void split_block(size_t idx, size_t size) {
    size_t last_idx = meta_nb - 1;

    if (last_idx > idx + 1) {
        size_t to_cpy = (size_t) &meta_pool[last_idx] - (size_t) &meta_pool[idx + 1];
        memcpy((void*) &meta_pool[idx + 2], (void*) &meta_pool[idx + 1], to_cpy);
    }

    memset((void*) &meta_pool[idx + 1], 0, sizeof(struct metadata_t));

    meta_pool[idx].flag = BUSY;
    size_t old_size = meta_pool[idx].size;
    meta_pool[idx].datasize = size;
    meta_pool[idx].csize = align_this(size);
    meta_pool[idx].size = meta_pool[idx].datasize + meta_pool[idx].csize;

    int fd = open("/dev/urandom", O_RDONLY);
    read(fd, meta_pool[idx].canary, meta_pool[idx].csize);
    close(fd);
    memcpy(meta_pool[idx].data + meta_pool[idx].datasize, meta_pool[idx].canary, meta_pool[idx].csize);

    // création bloc free après split
    meta_pool[idx + 1].flag = FREE;
    meta_pool[idx + 1].data = meta_pool[idx].data + meta_pool[idx].size;
    meta_pool[idx + 1].size = old_size - meta_pool[idx].size;
    meta_pool[idx + 1].datasize = meta_pool[idx + 1].size;
    meta_pool[idx + 1].csize = 0;

    meta_nb += 1;
}

// cherche bloc FREE avec espace suffisant
ssize_t get_free_block(size_t size) {
    for (size_t idx = 0; idx < meta_nb; idx++) {
        if (meta_pool[idx].flag == FREE && meta_pool[idx].size >= (size + align_this(size))) {
            return idx;
        }
    }
    return -1;
}

// retrouve l’index du pointeur
ssize_t lookup_ptr(void *p) {
    for (size_t idx = 0; idx < meta_nb; idx++) {
        if (meta_pool[idx].data == p) {
            return idx;
        }
    }
    return -1;
}

// alloc principale
void *my_malloc(size_t size)
{
    if (meta_nb == 0) {
        init_my_secmalloc();
    }

    ssize_t idx = get_free_block(size);
    size_t nb_block_max = meta_size / sizeof(struct metadata_t);

    // agrandit meta_pool si pleine
    if (meta_nb >= nb_block_max - 1) {
        my_log("[*] Need to increase metapool\n");
        void *new_pool = mremap(meta_pool, meta_size, meta_size + 4096, MREMAP_MAYMOVE);
        if (new_pool == MAP_FAILED) return NULL;

        meta_pool = new_pool;
        meta_size += 4096;
        nb_block_max = meta_size / sizeof(struct metadata_t);
    }

    // aucune free zone dispo, étendre data
    if (idx == -1) {
        idx = meta_nb - 1;
        size_t last_size = meta_pool[idx].size;

        if (last_size < size + align_this(size)) {
            size_t new_size = data_size + ((size + align_this(size)) - last_size);
            size_t new_page = (new_size / 4096) + 1;

            void *new_data = mremap(data_pool, data_size, new_page * 4096, MREMAP_MAYMOVE);
            if (new_data == MAP_FAILED) return NULL;

            data_pool = new_data;
            size_t incr = new_page * 4096 - data_size;
            data_size = new_page * 4096;
            last_size = incr;
        }

        meta_pool[idx].size = last_size;
        meta_pool[idx].datasize = last_size;
    }

    split_block(idx, size);
    return meta_pool[idx].data;
}

// libération + check overflow/double-free
void my_free(void *ptr)
{
    ssize_t idx = lookup_ptr(ptr);
    if (idx == -1) {
        my_log("Free %p - unknown\n", ptr);
        return;
    }

    if (memcmp(meta_pool[idx].canary, meta_pool[idx].data + meta_pool[idx].datasize, meta_pool[idx].csize) != 0) {
        my_log("Free %p - overflow\n", ptr);
    }

    if (meta_pool[idx].flag == FREE) {
        my_log("Free %p - double free\n");
    }

    meta_pool[idx].flag = FREE;
    meta_pool[idx].datasize = meta_pool[idx].size;
    meta_pool[idx].csize = 0;
}

// calloc = malloc + memset
void *my_calloc(size_t nmemb, size_t size)
{
    void *ptr = my_malloc(nmemb * size);
    memset(ptr, 0, nmemb * size);
    return ptr;
}

// realloc basique : new + copy + free
void *my_realloc(void *ptr, size_t size)
{
    void *res = my_malloc(size);
    memcpy(res, ptr, size);
    free(ptr);
    return res;
}

#ifdef DYNAMIC
// surcharges stdlib
void *malloc(size_t size) { return my_malloc(size); }
void free(void *ptr) { my_free(ptr); }
void *calloc(size_t nmemb, size_t size) { return my_calloc(nmemb, size); }
void *realloc(void *ptr, size_t size) { return my_realloc(ptr, size); }
#endif
