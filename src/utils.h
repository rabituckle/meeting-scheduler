#ifndef UTILS_H
#define UTILS_H

#include <time.h>
#include <stddef.h>
#include <stdbool.h>

/*
 * Chuyển chuỗi YYYY-MM-DD HH:MM thành time_t.
 * Trả về (time_t)-1 nếu chuỗi hoặc ngày giờ không hợp lệ.
 */
time_t string_to_time_t(const char *str);

/* Chuyển time_t thành chuỗi YYYY-MM-DD HH:MM. */
void time_t_to_string(time_t t, char *buf, size_t buf_size);

/*
 * Lấy thời điểm 00:00 thứ Hai của tuần chứa t.
 * Trả về (time_t)-1 nếu không chuyển đổi được.
 */
time_t get_monday_of_week(time_t t);

/*
 * Cộng số ngày theo lịch địa phương, không cộng cứng 86400 giây.
 * Trả về (time_t)-1 nếu không hợp lệ.
 */
time_t add_calendar_days(time_t t, int days);

#endif