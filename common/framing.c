#include "framing.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int framing_reader_init(FramingReader *reader, int fd, size_t max_line)
{
    if (reader == NULL || fd < 0 || max_line == 0) {
        return -1;
    }

    memset(reader, 0, sizeof(*reader));

    reader->buffer = malloc(max_line + 1);
    if (reader->buffer == NULL) {
        return -1;
    }

    reader->fd = fd;
    reader->capacity = max_line + 1;
    reader->max_line = max_line;

    return 0;
}

void framing_reader_destroy(FramingReader *reader)
{
    if (reader == NULL) {
        return;
    }

    free(reader->buffer);
    memset(reader, 0, sizeof(*reader));
    reader->fd = -1;
}

int framing_read_line(
    FramingReader *reader,
    char *out,
    size_t out_size,
    size_t *line_len
)
{
    if (reader == NULL || reader->buffer == NULL ||
        out == NULL || line_len == NULL ||
        out_size < reader->max_line + 1) {
        return -1;
    }

    *line_len = 0;

    while (1) {
        /*
         * Tìm ký tự kết thúc dòng trong dữ liệu đã nhận.
         */
        char *newline = memchr(
            reader->buffer + reader->start,
            '\n',
            reader->end - reader->start
        );

        if (newline != NULL) {
            size_t len = (size_t)(
                newline - (reader->buffer + reader->start)
            );

            if (len > reader->max_line) {
                return -2;
            }

            memcpy(out, reader->buffer + reader->start, len);
            out[len] = '\0';
            *line_len = len;

            /*
             * Giữ lại dữ liệu phía sau '\n'.
             * Có thể đó là message tiếp theo.
             */
            reader->start += len + 1;

            if (reader->start == reader->end) {
                reader->start = 0;
                reader->end = 0;
            }

            return 1;
        }

        /*
         * Chưa tìm thấy '\n'. Nếu buffer đã đầy,
         * dòng hiện tại chắc chắn vượt giới hạn.
         */
        if (reader->end == reader->capacity) {
            return -2;
        }

        /*
         * Dồn dữ liệu còn lại về đầu buffer để có chỗ nhận thêm.
         */
        if (reader->start > 0) {
            size_t remaining = reader->end - reader->start;

            memmove(
                reader->buffer,
                reader->buffer + reader->start,
                remaining
            );

            reader->start = 0;
            reader->end = remaining;
        }

        ssize_t received = recv(
            reader->fd,
            reader->buffer + reader->end,
            reader->capacity - reader->end,
            0
        );

        if (received > 0) {
            reader->end += (size_t)received;
            continue;
        }

        if (received == 0) {
            if (reader->start == reader->end) {
                return 0;
            }

            return -3;
        }

        if (errno == EINTR) {
            continue;
        }

        return -1;
    }
}

static int send_all(int fd, const char *data, size_t len)
{
    size_t sent = 0;

    while (sent < len) {
#ifdef MSG_NOSIGNAL
        ssize_t n = send(
            fd,
            data + sent,
            len - sent,
            MSG_NOSIGNAL
        );
#else
        ssize_t n = send(
            fd,
            data + sent,
            len - sent,
            0
        );
#endif

        if (n > 0) {
            sent += (size_t)n;
            continue;
        }

        if (n < 0 && errno == EINTR) {
            continue;
        }

        return -1;
    }

    return 0;
}

int framing_send_line(int fd, const char *line, size_t len)
{
    if (fd < 0 || line == NULL) {
        return -1;
    }

    /*
     * Không cho phép truyền sẵn newline.
     */
    if (memchr(line, '\n', len) != NULL) {
        return -1;
    }

    if (send_all(fd, line, len) != 0) {
        return -1;
    }

    const char newline = '\n';

    return send_all(fd, &newline, 1);
}