#include "utils.h"

#include <stdio.h>
#include <string.h>

/* So sánh các thành phần ngày giờ sau khi chuyển đổi. */
static bool same_datetime(
    const struct tm *a,
    const struct tm *b
) {
    return a->tm_year == b->tm_year &&
           a->tm_mon  == b->tm_mon  &&
           a->tm_mday == b->tm_mday &&
           a->tm_hour == b->tm_hour &&
           a->tm_min  == b->tm_min;
}

time_t string_to_time_t(const char *str) {
    if (str == NULL) {
        return (time_t)-1;
    }

    /*
     * Định dạng bắt buộc:
     * YYYY-MM-DD HH:MM
     * Độ dài chính xác là 16 ký tự.
     */
    if (strlen(str) != 16) {
        return (time_t)-1;
    }

    int year, month, day, hour, minute;
    int consumed = 0;

    if (sscanf(
            str,
            "%4d-%2d-%2d %2d:%2d%n",
            &year,
            &month,
            &day,
            &hour,
            &minute,
            &consumed
        ) != 5 || consumed != 16) {
        return (time_t)-1;
    }

    /* Kiểm tra giới hạn cơ bản trước khi gọi mktime(). */
    if (year < 1900 || year > 9999 ||
        month < 1 || month > 12 ||
        day < 1 || day > 31 ||
        hour < 0 || hour > 23 ||
        minute < 0 || minute > 59) {
        return (time_t)-1;
    }

    struct tm input = {0};

    input.tm_year = year - 1900;
    input.tm_mon = month - 1;
    input.tm_mday = day;
    input.tm_hour = hour;
    input.tm_min = minute;
    input.tm_sec = 0;
    input.tm_isdst = -1;

    struct tm expected = input;

    time_t result = mktime(&input);

    /*
     * mktime() có thể tự chuẩn hóa ngày sai.
     * Chuyển ngược lại để phát hiện các ngày như 30/02.
     */
    struct tm *converted_ptr = localtime(&result);

    if (converted_ptr == NULL) {
        return (time_t)-1;
    }

    struct tm converted = *converted_ptr;

    if (!same_datetime(&expected, &converted)) {
        return (time_t)-1;
    }

    return result;
}

void time_t_to_string(time_t t, char *buf, size_t buf_size) {
    if (buf == NULL || buf_size == 0) {
        return;
    }

    struct tm *tm_info = localtime(&t);

    if (tm_info == NULL ||
        strftime(buf, buf_size, "%Y-%m-%d %H:%M", tm_info) == 0) {
        snprintf(buf, buf_size, "N/A");
    }
}

time_t get_monday_of_week(time_t t) {
    struct tm *tm_ptr = localtime(&t);

    if (tm_ptr == NULL) {
        return (time_t)-1;
    }

    struct tm tm_info = *tm_ptr;

    tm_info.tm_hour = 0;
    tm_info.tm_min = 0;
    tm_info.tm_sec = 0;

    /* tm_wday: Chủ nhật = 0, thứ Hai = 1, ..., thứ Bảy = 6. */
    int days_to_monday =
        (tm_info.tm_wday == 0) ? 6 : tm_info.tm_wday - 1;

    tm_info.tm_mday -= days_to_monday;
    tm_info.tm_isdst = -1;

    return mktime(&tm_info);
}

time_t add_calendar_days(time_t t, int days) {
    struct tm *tm_ptr = localtime(&t);

    if (tm_ptr == NULL) {
        return (time_t)-1;
    }

    struct tm tm_info = *tm_ptr;

    /*
     * Cộng ngày theo lịch.
     * mktime() tự xử lý việc chuyển tháng/năm và DST.
     */
    tm_info.tm_mday += days;
    tm_info.tm_isdst = -1;

    return mktime(&tm_info);
}