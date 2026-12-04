#ifndef PASSWORD_H
#define PASSWORD_H

#include <stdbool.h>
#include <stddef.h>

int password_hash(
    const char *password,
    char *out_hash,
    size_t out_capacity
);

bool password_verify(
    const char *password,
    const char *stored_password
);

bool password_is_hash(const char *stored_password);

bool password_equal_constant_time(
    const char *a,
    const char *b
);

#endif
