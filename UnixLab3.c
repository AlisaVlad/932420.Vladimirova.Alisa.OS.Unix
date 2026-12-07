#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <limits.h>
#include <openssl/sha.h>

#define BUF_SIZE 4096

typedef struct {
    char path[PATH_MAX];
    unsigned char hash[SHA_DIGEST_LENGTH];
    ino_t inode;
    dev_t dev;
} FileInfo;

typedef struct {
    FileInfo* items;
    size_t count;
    size_t capacity;
} FileList;

void list_init(FileList* list) {
    list->count = 0;
    list->capacity = 64;
    list->items = malloc(list->capacity * sizeof(FileInfo));

    if (!list->items) {
        perror("malloc");
        exit(1);
    }
}

void list_add(FileList* list, const char* path, ino_t inode, dev_t dev) {
    if (list->count >= list->capacity) {
        list->capacity *= 2;
        FileInfo* tmp = realloc(list->items, list->capacity * sizeof(FileInfo));

        if (!tmp) {
            perror("realloc");
            free(list->items);
            exit(1);
        }

        list->items = tmp;
    }
    strncpy(list->items[list->count].path, path, PATH_MAX - 1);
    list->items[list->count].path[PATH_MAX - 1] = '\0';
    list->items[list->count].inode = inode;
    list->items[list->count].dev = dev;
    list->count++;
}

void scan_dir(const char* dir_path, FileList* list) {
    DIR* dir = opendir(dir_path);
    if (!dir) {
        perror(dir_path);
        return;
    }

    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        char full_path[PATH_MAX];
        snprintf(full_path, sizeof(full_path), "%s/%s", dir_path, entry->d_name);

        struct stat st;

        if (lstat(full_path, &st) == -1) {
            perror(full_path);
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            scan_dir(full_path, list);
        }
        else if (S_ISREG(st.st_mode)) {
            list_add(list, full_path, st.st_ino, st.st_dev);
        }
    }

    closedir(dir);
}

int calc_sha1(const char* path, unsigned char out_hash[SHA_DIGEST_LENGTH]) {
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror(path);
        return -1;
    }

    SHA_CTX ctx;
    SHA1_Init(&ctx);

    char buf[BUF_SIZE];
    ssize_t bytes_read;
    while ((bytes_read = read(fd, buf, sizeof(buf))) > 0) {
        SHA1_Update(&ctx, buf, bytes_read);
    }

    if (bytes_read == -1) {
        perror("read");
        close(fd);
        return -1;
    }

    SHA1_Final(out_hash, &ctx);
    close(fd);
    return 0;
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Использование: %s <каталог>\n", argv[0]);
        return 1;
    }

    FileList list;
    list_init(&list);

    scan_dir(argv[1], &list);
    printf("Найдено обычных файлов: %zu\n", list.count);

    int* valid = calloc(list.count, sizeof(int));
    if (!valid) {
        perror("calloc"); 
        free(list.items);
        return 1;
    }

    for (size_t i = 0; i < list.count; i++) {
        if (calc_sha1(list.items[i].path, list.items[i].hash) == 0) {
            valid[i] = 1;
        }
    }

    for (size_t i = 0; i < list.count; i++) {
        if (!valid[i]) continue;

        for (size_t j = i + 1; j < list.count; j++) {
            if (!valid[j]) continue;

            if (memcmp(list.items[i].hash, list.items[j].hash, SHA_DIGEST_LENGTH) == 0) {
                if (list.items[i].dev == list.items[j].dev && list.items[i].inode == list.items[j].inode) {
                    valid[j] = 0;
                    continue;
                }

                if (list.items[i].dev != list.items[j].dev) {
                    fprintf(stderr, "Разные ФС, пропуск: %s и %s\n", list.items[i].path, list.items[j].path);
                    continue;
                }

                if (unlink(list.items[j].path) == -1) {
                    perror("unlink");
                    continue;
                }

                if (link(list.items[i].path, list.items[j].path) == -1) {
                    perror("link");
                    continue;
                }

                printf("Создана жёсткая ссылка: %s -> %s\n", list.items[j].path, list.items[i].path);

                valid[j] = 0;
            }
        }
    }

    free(valid);
    free(list.items);
    return 0;
}