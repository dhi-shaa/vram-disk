CC      = gcc
CFLAGS  = -Wall -O2
LDFLAGS = -lrt -lpthread

all: vrd_cli
	chmod +x vramdisk.sh

vrd_cli: main.c vramdisk.c web.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -f vrd_cli
