#ifndef _SECMALLOC_PRIVATE_H
#define _SECMALLOC_PRIVATE_H

#include "my_secmalloc.h"

enum state_t {
    NONE = 0,
    FREE = 1,
    BUSY = 2
};

struct metadata_t {
    enum state_t flag;
    void *data;
    size_t size;
    size_t datasize;
    size_t csize; // taille du canary
    unsigned char canary[32]; 
};


void my_log(char *fmt, ...);


void init_metapool(void);
void init_datapool(void);
void init_my_secmalloc(void);

// Fonction d'assignement
void assign_meta_block_to_data_as_free(size_t idx, void *ptr, size_t size);


void split_block(size_t idx, size_t size);

// Alignement

static inline size_t align_this(size_t datasize) {
    return 16 + (16 - (datasize % 16));
}


void    *my_malloc(size_t size);
void    my_free(void *ptr);
void    *my_calloc(size_t nmemb, size_t size);
void    *my_realloc(void *ptr, size_t size);

#endif
