#include "vramdisk.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <semaphore.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static VRAMDisk *disk = NULL;
static sem_t    *lock = NULL;

void vrd_init(void) {
    umask(0);  // ensure 0666 permissions aren't masked out
    int fd = shm_open(VRD_DISK_NAME, O_CREAT | O_TRUNC | O_RDWR, 0666);
    if (fd < 0) {
        perror("shm_open failed");
        return;
    }
    fchmod(fd, 0666);
    if (ftruncate(fd, sizeof(VRAMDisk)) < 0) {
        perror("ftruncate failed");
        close(fd);
        return;
    }
    disk = mmap(NULL, sizeof(VRAMDisk),
                PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (disk == MAP_FAILED) {
        perror("mmap failed");
        close(fd);
        return;
    }
    close(fd);
    sem_unlink(VRD_SEM_NAME);
    lock = sem_open(VRD_SEM_NAME, O_CREAT, 0666, 1);
    if (lock == SEM_FAILED) {
        perror("sem_open failed");
        return;
    }
    memset(disk->fat, 0, sizeof(disk->fat));
    printf("[vramdisk] Initialised: %d sectors x %d bytes = %d KB\n",
           VRD_NUM_SECTORS, VRD_SECTOR_SIZE,
           VRD_NUM_SECTORS * VRD_SECTOR_SIZE / 1024);
    printf("[vramdisk] Shared memory permissions set to 0666\n");
    printf("[vramdisk] Both users can now access the disk\n");
}

int vrd_open(void) {
    int fd = shm_open(VRD_DISK_NAME, O_RDWR, 0666);
    if (fd < 0) {
        perror("shm_open failed — run init first");
        return -1;
    }
    disk = mmap(NULL, sizeof(VRAMDisk),
                PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (disk == MAP_FAILED) {
        perror("mmap failed");
        close(fd);
        return -1;
    }
    close(fd);
    lock = sem_open(VRD_SEM_NAME, 0);
    if (lock == SEM_FAILED) {
        perror("sem_open failed");
        return -1;
    }
    return 0;
}

void vrd_close(void) {
    if (disk) munmap(disk, sizeof(VRAMDisk));
    if (lock) sem_close(lock);
    disk = NULL;
    lock = NULL;
}

int vrd_write(const char *filename, const void *data, size_t len) {
    sem_wait(lock);
    int sectors_needed = (len + VRD_SECTOR_SIZE - 1) / VRD_SECTOR_SIZE;
    int fat_slot = -1;
    int start    = -1;
    for (int i = 0; i < VRD_MAX_FILES; i++) {
        if (!disk->fat[i].in_use) {
            fat_slot = i;
            break;
        }
    }
    if (fat_slot < 0) {
        fprintf(stderr, "[vramdisk] FAT full — max %d files\n", VRD_MAX_FILES);
        sem_post(lock);
        return -1;
    }
    for (int s = 0; s <= VRD_NUM_SECTORS - sectors_needed; s++) {
        int ok = 1;
        for (int k = 0; k < sectors_needed && ok; k++) {
            for (int f = 0; f < VRD_MAX_FILES; f++) {
                if (!disk->fat[f].in_use) continue;
                int fs = disk->fat[f].start_sector;
                int fe = fs + (disk->fat[f].size + VRD_SECTOR_SIZE - 1)
                             / VRD_SECTOR_SIZE;
                if (s + k >= fs && s + k < fe) {
                    ok = 0;
                    break;
                }
            }
        }
        if (ok) {
            start = s;
            break;
        }
    }
    if (start < 0) {
        fprintf(stderr, "[vramdisk] No contiguous space for '%s'\n", filename);
        sem_post(lock);
        return -1;
    }
    memcpy(&disk->sectors[start], data, len);
    strncpy(disk->fat[fat_slot].name, filename, VRD_NAME_LEN - 1);
    disk->fat[fat_slot].name[VRD_NAME_LEN - 1] = '\0';
    disk->fat[fat_slot].start_sector = start;
    disk->fat[fat_slot].size         = len;
    disk->fat[fat_slot].in_use       = 1;
    sem_post(lock);
    return 0;
}

int vrd_read(const char *filename, void *buf, size_t len) {
    sem_wait(lock);
    for (int i = 0; i < VRD_MAX_FILES; i++) {
        if (disk->fat[i].in_use &&
            strcmp(disk->fat[i].name, filename) == 0) {
            size_t copy = len < disk->fat[i].size
                        ? len : disk->fat[i].size;
            memcpy(buf, &disk->sectors[disk->fat[i].start_sector], copy);
            sem_post(lock);
            return (int)copy;
        }
    }
    sem_post(lock);
    return -1;
}

void vrd_ls(void) {
    sem_wait(lock);
    printf("%-40s  %-10s  %s\n", "Name", "Size", "Start sector");
    printf("%-40s  %-10s  %s\n", "----", "----", "------------");
    int found = 0;
    for (int i = 0; i < VRD_MAX_FILES; i++) {
        if (disk->fat[i].in_use) {
            printf("%-40s  %-10zu  %d\n",
                   disk->fat[i].name,
                   disk->fat[i].size,
                   disk->fat[i].start_sector);
            found++;
        }
    }
    if (!found) printf("(no files on disk)\n");
    sem_post(lock);
}

int vrd_wipe(const char *filename) {
    sem_wait(lock);
    for (int i = 0; i < VRD_MAX_FILES; i++) {
        if (disk->fat[i].in_use &&
            strcmp(disk->fat[i].name, filename) == 0) {
            int start = disk->fat[i].start_sector;
            int count = (disk->fat[i].size + VRD_SECTOR_SIZE - 1)
                        / VRD_SECTOR_SIZE;
            memset(&disk->sectors[start], 0, count * VRD_SECTOR_SIZE);
            memset(&disk->fat[i], 0, sizeof(FATEntry));
            sem_post(lock);
            return 0;
        }
    }
    sem_post(lock);
    return -1;
}
