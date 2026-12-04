#define _GNU_SOURCE

#include "password.h"

#include <crypt.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#define SALT_LENGTH 16

static const char SALT_ALPHABET[] =
    "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

/*
 * Đọc đủ số byte ngẫu nhiên từ /dev/urandom.
 */
static int random_bytes(unsigned char *buffer, size_t length) {
    if (buffer == NULL) {
        return -1;
    }

    int fd = open("/dev/urandom", O_RDONLY);

    if (fd < 0) {
        return -1;
    }

    size_t offset = 0;

    while (offset < length) {
        ssize_t n = read(fd, buffer + offset, length - offset);

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }

            close(fd);
            return -1;
        }

        if (n == 0) {
            close(fd);
            return -1;
        }

        offset += (size_t)n;
    }

    close(fd);
    return 0;
}

bool password_equal_constant_time(
    const char *a,
    const char *b
) {
    if (a == NULL || b == NULL) {
        return false;
    }

    size_t len_a = strlen(a);
    size_t len_b = strlen(b);

    size_t max_len = len_a > len_b ? len_a : len_b;
    unsigned int diff = (unsigned int)(len_a ^ len_b);

    for (size_t i = 0; i < max_len; i++) {
        unsigned char ca = i < len_a ? (unsigned char)a[i] : 0;
        unsigned char cb = i < len_b ? (unsigned char)b[i] : 0;

        diff |= (unsigned int)(ca ^ cb);
    }

    return diff == 0;
}

/*
 * Nhận diện SHA-512 crypt hash.
 * Mật khẩu đầu vào hợp lệ hiện giới hạn tối đa 64 byte,
 * trong khi hash SHA-512 crypt dài hơn giới hạn này.
 */
bool password_is_hash(const char *stored_password) {
    if (stored_password == NULL ||
        strncmp(stored_password, "$6$", 3) != 0) {
        return false;
    }

    return strlen(stored_password) > 64;
}

int password_hash(
    const char *password,
    char *out_hash,
    size_t out_capacity
) {
    if (password == NULL ||
        out_hash == NULL ||
        out_capacity == 0) {
        return -1;
    }

    unsigned char random_data[SALT_LENGTH];

    if (random_bytes(random_data, sizeof(random_data)) != 0) {
        return -1;
    }

    char setting[32];

    memcpy(setting, "$6$", 3);

    for (size_t i = 0; i < SALT_LENGTH; i++) {
        setting[3 + i] =
            SALT_ALPHABET[random_data[i] & 0x3F];
    }

    setting[3 + SALT_LENGTH] = '$';
    setting[4 + SALT_LENGTH] = '\0';

    struct crypt_data data = {0};

    char *result = crypt_r(password, setting, &data);

    if (result == NULL) {
        return -1;
    }

    size_t hash_length = strlen(result);

    if (hash_length + 1 > out_capacity) {
        return -1;
    }

    memcpy(out_hash, result, hash_length + 1);

    return 0;
}

bool password_verify(
    const char *password,
    const char *stored_password
) {
    if (password == NULL ||
        stored_password == NULL ||
        !password_is_hash(stored_password)) {
        return false;
    }

    struct crypt_data data = {0};

    char *computed = crypt_r(password, stored_password, &data);

    if (computed == NULL) {
        return false;
    }

    return password_equal_constant_time(
        computed,
        stored_password
    );
}
