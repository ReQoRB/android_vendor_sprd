#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int write_int(char const *path, int value) {
    int fd = open(path, O_RDWR);
    if (fd >= 0) {
        char buffer[20];
        int bytes = snprintf(buffer, sizeof(buffer), "%d\n", value);
        ssize_t amt = write(fd, buffer, (size_t)bytes);
        close(fd);
        return amt == -1 ? -errno : 0;
    }
    return -errno;
}

int write_str(char const *path, const char *value) {
    int fd = open(path, O_RDWR);
    if (fd >= 0) {
        ssize_t amt = write(fd, value, strlen(value));
        close(fd);
        return amt == -1 ? -errno : 0;
    }
    return -errno;
}

int read_int(char const *path, int *value) {
    int fd = open(path, O_RDONLY);
    if (fd >= 0) {
        char buffer[20] = {0};
        ssize_t amt = read(fd, buffer, sizeof(buffer) - 1);
        close(fd);
        if (amt > 0 && value) {
            *value = atoi(buffer);
            return 0;
        }
        return -errno;
    }
    return -errno;
}
