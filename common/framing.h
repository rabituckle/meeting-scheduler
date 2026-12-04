#ifndef FRAMING_H
#define FRAMING_H

#include <stddef.h>
#include <sys/types.h>

typedef struct {
    int fd;
    char *buffer;
    size_t capacity;
    size_t max_line;
    size_t start;
    size_t end;
} FramingReader;

/*
 * Khởi tạo reader cho một socket.
 * max_line: kích thước tối đa của nội dung một dòng, không tính '\n'.
 * Trả về 0 nếu thành công, -1 nếu lỗi.
 */
int framing_reader_init(FramingReader *reader, int fd, size_t max_line);

/* Giải phóng bộ nhớ của reader. */
void framing_reader_destroy(FramingReader *reader);

/*
 * Đọc trọn một dòng.
 *
 * Trả về:
 *   1  : Đọc thành công, line_len chứa độ dài dòng.
 *   0  : Socket đóng và không còn dữ liệu.
 *  -1  : Lỗi socket hoặc tham số không hợp lệ.
 *  -2  : Dòng vượt quá giới hạn.
 *  -3  : Socket đóng khi dòng chưa hoàn chỉnh.
 */
int framing_read_line(
    FramingReader *reader,
    char *out,
    size_t out_size,
    size_t *line_len
);

/*
 * Gửi một dòng và tự động thêm '\n'.
 * Không truyền '\n' trong line.
 * Trả về 0 nếu thành công, -1 nếu lỗi.
 */
int framing_send_line(int fd, const char *line, size_t len);

#endif