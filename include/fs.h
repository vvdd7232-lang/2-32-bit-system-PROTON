#ifndef FS_H
#define FS_H

#include "proton.h"

#define FS_MAX_FILES 24
#define FS_MAX_NAME  32
#define FS_MAX_SIZE  2048

typedef struct fs_file {
    char     name[FS_MAX_NAME];
    char     data[FS_MAX_SIZE];
    uint32_t size;
    bool     used;
    bool     readonly;
} fs_file_t;

void       fs_init(void);
void       fs_list(void);
fs_file_t *fs_find(const char *name);
int        fs_create(const char *name, const char *data, uint32_t size, bool ro);
int        fs_write(const char *name, const char *data, uint32_t size);
int        fs_remove(const char *name);
int        fs_count(void);

#endif
