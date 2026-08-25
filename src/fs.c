#include "fs.h"
#include "vga.h"
#include "string.h"

static fs_file_t files[FS_MAX_FILES];

static const char *motd =
    "Welcome to PROTON 32-bit System.\n"
    "Booted by GNU GRUB. Type 'help' in the shell.\n";

static const char *readme =
    "PROTON is a 32-bit protected-mode operating system.\n"
    "It boots through a Multiboot-compliant GNU GRUB loader,\n"
    "sets up GDT/IDT/PIC/PIT, and runs a VGA text shell.\n";

static const char *grubcfg =
    "set timeout=5\n"
    "set default=0\n"
    "menuentry \"PROTON 32-bit System\" {\n"
    "    multiboot /boot/proton.bin\n"
    "    boot\n"
    "}\n";

void fs_init(void) {
    memset(files, 0, sizeof(files));
    fs_create("README", readme, (uint32_t)strlen(readme), true);
    fs_create("motd", motd, (uint32_t)strlen(motd), true);
    fs_create("grub.cfg", grubcfg, (uint32_t)strlen(grubcfg), true);
    fs_create("version", PROTON_NAME " " PROTON_VERSION " (" PROTON_CODENAME ")\n",
              0, true);
    /* size 0 means compute */
    fs_file_t *v = fs_find("version");
    if (v) {
        v->size = (uint32_t)strlen(v->data);
        v->readonly = true;
    }
}

fs_file_t *fs_find(const char *name) {
    if (!name) {
        return 0;
    }
    if (name[0] == '/') {
        name++;
    }
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (files[i].used && strcmp(files[i].name, name) == 0) {
            return &files[i];
        }
    }
    return 0;
}

int fs_create(const char *name, const char *data, uint32_t size, bool ro) {
    if (fs_find(name)) {
        return -1;
    }
    if (size >= FS_MAX_SIZE) {
        size = FS_MAX_SIZE - 1;
    }
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (!files[i].used) {
            memset(&files[i], 0, sizeof(files[i]));
            strncpy(files[i].name, name, FS_MAX_NAME - 1);
            if (data && size) {
                memcpy(files[i].data, data, size);
            }
            files[i].size = size;
            files[i].used = true;
            files[i].readonly = ro;
            return 0;
        }
    }
    return -2;
}

int fs_write(const char *name, const char *data, uint32_t size) {
    fs_file_t *f = fs_find(name);
    if (!f) {
        return fs_create(name, data, size, false);
    }
    if (f->readonly) {
        return -3;
    }
    if (size >= FS_MAX_SIZE) {
        size = FS_MAX_SIZE - 1;
    }
    memcpy(f->data, data, size);
    f->data[size] = 0;
    f->size = size;
    return 0;
}

int fs_remove(const char *name) {
    fs_file_t *f = fs_find(name);
    if (!f) {
        return -1;
    }
    if (f->readonly) {
        return -3;
    }
    f->used = false;
    return 0;
}

void fs_list(void) {
    kprintf("name                             size  flags\n");
    kprintf("-------------------------------- ----  -----\n");
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (files[i].used) {
            kprintf("%-32s %4u  %s\n",
                    files[i].name, files[i].size,
                    files[i].readonly ? "ro" : "rw");
        }
    }
}

int fs_count(void) {
    int n = 0;
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (files[i].used) {
            n++;
        }
    }
    return n;
}
