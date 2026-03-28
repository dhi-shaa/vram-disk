#include "vramdisk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void launch_web();

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: vrd_cli <command> [args]\n");
        printf("Commands: init | ls | write <name> <file> | read <name> | wipe <name> | web\n");
        return 1;
    }

    if (strcmp(argv[1], "init") == 0) {
        vrd_init();

    } else if (strcmp(argv[1], "ls") == 0) {
        if (vrd_open() < 0) {
            fprintf(stderr, "Disk not initialised. Run init first.\n");
            return 1;
        }
        vrd_ls();
        vrd_close();

    } else if (strcmp(argv[1], "write") == 0) {
        if (argc < 4) {
            fprintf(stderr, "Usage: vrd_cli write <name> <filepath>\n");
            return 1;
        }
        if (vrd_open() < 0) {
            fprintf(stderr, "Disk not initialised. Run init first.\n");
            return 1;
        }
        FILE *f = fopen(argv[3], "rb");
        if (!f) { perror("fopen"); return 1; }
        fseek(f, 0, SEEK_END);
        long size = ftell(f);
        rewind(f);
        char *buf = malloc(size);
        if (fread(buf, 1, size, f) != (size_t)size) {
            fprintf(stderr, "fread failed\n");
            free(buf);
            fclose(f);
            return 1;
        }
        fclose(f);
        int result = vrd_write(argv[2], buf, size);
        if (result == 0) printf("Written '%s' (%ld bytes)\n", argv[2], size);
        free(buf);
        vrd_close();

    } else if (strcmp(argv[1], "read") == 0) {
        if (argc < 3) {
            fprintf(stderr, "Usage: vrd_cli read <name>\n");
            return 1;
        }
        if (vrd_open() < 0) {
            fprintf(stderr, "Disk not initialised. Run init first.\n");
            return 1;
        }
        char buf[VRD_NUM_SECTORS * VRD_SECTOR_SIZE];
        int bytes = vrd_read(argv[2], buf, sizeof(buf));
        if (bytes < 0) {
            fprintf(stderr, "File '%s' not found.\n", argv[2]);
            return 1;
        }
        fwrite(buf, 1, bytes, stdout);
        printf("\n");
        vrd_close();

    } else if (strcmp(argv[1], "wipe") == 0) {
        if (argc < 3) {
            fprintf(stderr, "Usage: vrd_cli wipe <name>\n");
            return 1;
        }
        if (vrd_open() < 0) {
            fprintf(stderr, "Disk not initialised. Run init first.\n");
            return 1;
        }
        int result = vrd_wipe(argv[2]);
        if (result == 0) printf("'%s' wiped.\n", argv[2]);
        else fprintf(stderr, "File '%s' not found.\n", argv[2]);
        vrd_close();

    } else if (strcmp(argv[1], "web") == 0) {
        launch_web();

    } else {
        fprintf(stderr, "Unknown command: %s\n", argv[1]);
        return 1;
    }

    return 0;
}
