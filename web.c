#include "vramdisk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>

#define PORT 8080
#define BUF  65536

static VRAMDisk *open_disk_ro() {
    int fd = shm_open(VRD_DISK_NAME, O_RDONLY, 0666);
    if (fd < 0) return NULL;
    VRAMDisk *d = mmap(NULL, sizeof(VRAMDisk),
                       PROT_READ, MAP_SHARED, fd, 0);
    close(fd);
    return d;
}

static void url_decode(char *dst, const char *src, int max) {
    int i = 0, j = 0;
    while (src[i] && j < max - 1) {
        if (src[i] == '%' && src[i+1] && src[i+2]) {
            char hex[3] = { src[i+1], src[i+2], 0 };
            dst[j++] = (char)strtol(hex, NULL, 16);
            i += 3;
        } else if (src[i] == '+') {
            dst[j++] = ' ';
            i++;
        } else {
            dst[j++] = src[i++];
        }
    }
    dst[j] = '\0';
}

static void get_param(const char *qs, const char *key,
                      char *out, int max) {
    out[0] = '\0';
    if (!qs) return;
    char search[128];
    snprintf(search, sizeof(search), "%s=", key);
    const char *p = strstr(qs, search);
    if (!p) return;
    p += strlen(search);
    char raw[BUF];
    int i = 0;
    while (*p && *p != '&' && i < (int)sizeof(raw) - 1)
        raw[i++] = *p++;
    raw[i] = '\0';
    url_decode(out, raw, max);
}

static void build_page(char *out, int maxlen) {
    VRAMDisk *d    = open_disk_ro();
    int file_count = 0;
    int used_secs  = 0;
    char rows[16384];
    rows[0] = '\0';
    if (d) {
        for (int i = 0; i < VRD_MAX_FILES; i++) {
            if (!d->fat[i].in_use) continue;
            file_count++;
            used_secs += (d->fat[i].size + VRD_SECTOR_SIZE - 1)
                          / VRD_SECTOR_SIZE;
            char row[512];
            snprintf(row, sizeof(row),
                "<tr>"
                "<td>%s</td>"
                "<td>%zu B</td>"
                "<td>%d</td>"
                "<td><span class='badge'>active</span></td>"
                "<td>"
                "<a href='/read?name=%s' class='btn btn-b'>Read</a> "
                "<a href='/wipe?name=%s' class='btn btn-r'"
                " onclick=\"return confirm('Wipe %s?')\">Wipe</a>"
                "</td>"
                "</tr>",
                d->fat[i].name,
                d->fat[i].size,
                d->fat[i].start_sector,
                d->fat[i].name,
                d->fat[i].name,
                d->fat[i].name);
            strncat(rows, row, sizeof(rows) - strlen(rows) - 1);
        }
        munmap(d, sizeof(VRAMDisk));
    }
    double pct   = (double)used_secs / VRD_NUM_SECTORS * 100.0;
    int  free_kb = (VRD_NUM_SECTORS - used_secs) * VRD_SECTOR_SIZE / 1024;
    snprintf(out, maxlen,
"<!DOCTYPE html><html><head><meta charset='UTF-8'>"
"<title>V-RAMDisk</title>"
"<style>"
"*{box-sizing:border-box;margin:0;padding:0}"
"body{font-family:sans-serif;background:#0f0f1a;color:#ccccee}"
".topbar{background:#1a1a2e;padding:12px 24px;display:flex;"
"align-items:center;justify-content:space-between}"
".logo{color:#7dd3a8;font-size:18px;font-weight:600}"
".dot{width:9px;height:9px;border-radius:50%%;background:#5dcaa5;"
"display:inline-block;margin-right:6px}"
".online{color:#5dcaa5;font-size:13px}"
".body{padding:20px;max-width:900px;margin:0 auto}"
".cards{display:grid;grid-template-columns:repeat(3,1fr);"
"gap:12px;margin-bottom:18px}"
".card{background:#1a1a2e;border-radius:8px;padding:14px 16px;"
"border:1px solid #2a2a4a}"
".card-val{font-size:26px;font-weight:600;color:#7dd3a8;"
"font-family:monospace}"
".card-lbl{font-size:12px;color:#6666aa;margin-top:4px}"
".section{background:#1a1a2e;border-radius:8px;"
"border:1px solid #2a2a4a;margin-bottom:14px;overflow:hidden}"
".sec-hdr{padding:10px 16px;border-bottom:1px solid #2a2a4a;"
"font-size:13px;color:#8888cc;font-weight:600}"
".prog-wrap{margin:10px 16px;background:#0f0f1a;"
"border-radius:4px;height:10px;overflow:hidden}"
".prog-fill{background:#1d9e75;height:100%%}"
".prog-lbl{padding:4px 16px 10px;font-size:11px;color:#6666aa}"
"table{width:100%%;border-collapse:collapse;font-size:13px}"
"th{padding:9px 16px;text-align:left;color:#6666aa;"
"font-weight:600;background:#12122a}"
"td{padding:9px 16px;border-top:1px solid #1e1e3a;"
"font-family:monospace}"
".badge{background:#0f3d2a;color:#5dcaa5;font-size:10px;"
"padding:2px 8px;border-radius:99px}"
".btn{padding:4px 12px;border-radius:4px;border:none;"
"font-size:12px;cursor:pointer;text-decoration:none;"
"display:inline-block;font-family:sans-serif}"
".btn-b{background:#2a2a5a;color:#aaaaee}"
".btn-r{background:#a32d2d;color:#fff}"
".btn-g{background:#1d9e75;color:#fff}"
".btns{padding:10px 16px;border-top:1px solid #2a2a4a}"
".write-row{display:flex;gap:8px;padding:12px 16px 8px;"
"align-items:center}"
"input[type=text]{background:#0f0f1a;border:1px solid #2a2a4a;"
"border-radius:5px;padding:7px 10px;color:#ccccee;"
"font-size:13px;font-family:monospace;width:100%%}"
"textarea{background:#0f0f1a;border:1px solid #2a2a4a;"
"border-radius:5px;padding:8px 10px;color:#ccccee;"
"font-size:13px;font-family:monospace;width:100%%;resize:vertical}"
"</style></head><body>"
"<div class='topbar'>"
"<span class='logo'>V-RAMDisk</span>"
"<span><span class='dot'></span>"
"<span class='online'>disk online — user 24pt25</span></span>"
"</div>"
"<div class='body'>"
"<div class='cards'>"
"<div class='card'><div class='card-val'>%d</div>"
"<div class='card-lbl'>Files stored</div></div>"
"<div class='card'><div class='card-val'>1 MB</div>"
"<div class='card-lbl'>Total capacity</div></div>"
"<div class='card'><div class='card-val'>%d KB</div>"
"<div class='card-lbl'>Free space</div></div>"
"</div>"
"<div class='section'>"
"<div class='sec-hdr'>Disk usage</div>"
"<div class='prog-wrap'>"
"<div class='prog-fill' style='width:%.1f%%'></div></div>"
"<div class='prog-lbl'>%d / %d sectors used (%.1f%%)</div>"
"</div>"
"<div class='section'>"
"<div class='sec-hdr'>Files on RAM disk</div>"
"<table><thead><tr>"
"<th>Filename</th><th>Size</th>"
"<th>Sector</th><th>Status</th><th>Actions</th>"
"</tr></thead>"
"<tbody>%s</tbody></table>"
"<div class='btns'>"
"<a href='/' class='btn btn-g'>Refresh</a>"
"</div></div>"
"<div class='section'>"
"<div class='sec-hdr'>Write to RAM disk</div>"
"<form method='POST' action='/write'>"
"<div class='write-row'>"
"<input type='text' name='name'"
" placeholder='entry name (e.g. myfile)'/>"
"</div>"
"<div style='padding:0 16px 8px'>"
"<textarea name='content' rows='5'"
" placeholder='type or paste content here...'></textarea>"
"</div>"
"<div style='padding:0 16px 12px'>"
"<button type='submit' class='btn btn-g'>Write to disk</button>"
"</div>"
"</form></div>"
"</div></body></html>",
    file_count, free_kb, pct,
    used_secs, VRD_NUM_SECTORS, pct,
    rows);
}

static void handle(int client) {
    char req[BUF];
    int n = read(client, req, BUF - 1);
    if (n <= 0) { close(client); return; }
    req[n] = '\0';
    char method[8], fullpath[256];
    sscanf(req, "%7s %255s", method, fullpath);
    char path[256];
    char *qs = NULL;
    strncpy(path, fullpath, sizeof(path));
    char *q = strchr(path, '?');
    if (q) { *q = '\0'; qs = q + 1; }
    char resp_hdr[256];
    char body[BUF * 4];
    body[0] = '\0';
    if (strcmp(path, "/") == 0) {
        build_page(body, sizeof(body));
        snprintf(resp_hdr, sizeof(resp_hdr),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html\r\n"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n\r\n",
            strlen(body));
    } else if (strcmp(path, "/write") == 0) {
        char name[VRD_NAME_LEN];
        char content[VRD_SECTOR_SIZE * 8];
        name[0]    = '\0';
        content[0] = '\0';
        if (strcmp(method, "POST") == 0) {
            char *body_start = strstr(req, "\r\n\r\n");
            if (body_start) {
                body_start += 4;
                get_param(body_start, "name",    name,    sizeof(name));
                get_param(body_start, "content", content, sizeof(content));
            }
        } else {
            get_param(qs, "name",    name,    sizeof(name));
            get_param(qs, "content", content, sizeof(content));
        }
        if (strlen(name) > 0 && strlen(content) > 0) {
            if (vrd_open() == 0) {
                vrd_write(name, content, strlen(content));
                vrd_close();
            }
        }
        snprintf(resp_hdr, sizeof(resp_hdr),
            "HTTP/1.1 302 Found\r\n"
            "Location: /\r\n"
            "Connection: close\r\n\r\n");
    } else if (strcmp(path, "/wipe") == 0) {
        char name[VRD_NAME_LEN];
        get_param(qs, "name", name, sizeof(name));
        if (vrd_open() == 0) {
            vrd_wipe(name);
            vrd_close();
        }
        snprintf(resp_hdr, sizeof(resp_hdr),
            "HTTP/1.1 302 Found\r\n"
            "Location: /\r\n"
            "Connection: close\r\n\r\n");
    } else if (strcmp(path, "/read") == 0) {
        char name[VRD_NAME_LEN];
        get_param(qs, "name", name, sizeof(name));
        int content_size = VRD_NUM_SECTORS * VRD_SECTOR_SIZE;
        char *content = malloc(content_size);
        if (!content) { close(client); return; }
        memset(content, 0, content_size);
        int bytes = -1;
        if (vrd_open() == 0) {
            bytes = vrd_read(name, content, content_size - 1);
            vrd_close();
        }
        if (bytes > 0) {
            content[bytes] = '\0';
            snprintf(body, sizeof(body),
                "<!DOCTYPE html><html><head>"
                "<meta charset='UTF-8'>"
                "<title>%s</title>"
                "<style>"
                "body{font-family:sans-serif;background:#0f0f1a;"
                "color:#ccccee;padding:30px}"
                "pre{background:#1a1a2e;padding:16px;"
                "border-radius:8px;border:1px solid #2a2a4a;"
                "font-size:14px;white-space:pre-wrap;color:#7dd3a8}"
                "a{color:#5dcaa5}"
                "h2{margin-bottom:12px}"
                "</style></head><body>"
                "<h2>%s</h2>"
                "<pre>%s</pre><br>"
                "<a href='/'>back to dashboard</a>"
                "</body></html>",
                name, name, content);
        } else {
            snprintf(body, sizeof(body),
                "<html><body style='background:#0f0f1a;"
                "color:#f09595;font-family:sans-serif;padding:30px'>"
                "File '%s' not found. "
                "<a href='/' style='color:#5dcaa5'>back</a>"
                "</body></html>",
                name);
        }
        free(content);
        snprintf(resp_hdr, sizeof(resp_hdr),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html\r\n"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n\r\n",
            strlen(body));
    } else {
        snprintf(body, sizeof(body), "404 Not Found");
        snprintf(resp_hdr, sizeof(resp_hdr),
            "HTTP/1.1 404 Not Found\r\n"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n\r\n",
            strlen(body));
    }
    write(client, resp_hdr, strlen(resp_hdr));
    if (strlen(body) > 0)
        write(client, body, strlen(body));
    close(client);
}

static void reap_children(int sig) {
    (void)sig;
    while (waitpid(-1, NULL, WNOHANG) > 0);
}

void launch_web() {
    signal(SIGCHLD, reap_children);
    int server = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    struct sockaddr_in addr;
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(PORT);
    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind failed");
        return;
    }
    listen(server, 10);
    printf("V-RAMDisk web UI running at http://localhost:%d\n", PORT);
    printf("Press Ctrl+C to stop.\n");
    while (1) {
        int client = accept(server, NULL, NULL);
        if (client < 0) continue;
        pid_t pid = fork();
        if (pid == 0) {
            close(server);
            handle(client);
            exit(0);
        } else {
            close(client);
        }
    }
}
