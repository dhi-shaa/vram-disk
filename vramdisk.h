#pragma once
#include <stddef.h>

#define VRD_DISK_NAME   "/vramdisk"
#define VRD_SEM_NAME    "/vramdisk_lock"
#define VRD_SECTOR_SIZE 512          // bytes per block
#define VRD_NUM_SECTORS 2048         // total sectors (1 MB disk)
#define VRD_MAX_FILES   64
#define VRD_NAME_LEN    64

// One entry in the File Allocation Table
typedef struct {
    char   name[VRD_NAME_LEN];
    int    start_sector;
    size_t size;
    int    in_use;
} FATEntry;

// The entire disk layout mapped into shared memory
typedef struct {
    FATEntry fat[VRD_MAX_FILES];
    char     sectors[VRD_NUM_SECTORS][VRD_SECTOR_SIZE];
} VRAMDisk;

// Public API
int    vrd_open(void);
void   vrd_close(void);
int    vrd_write(const char *filename, const void *data, size_t len);
int    vrd_read (const char *filename, void *buf,        size_t len);
void   vrd_ls   (void);
int    vrd_wipe (const char *filename);
void   vrd_init (void);
