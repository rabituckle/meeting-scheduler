import java.time.DayOfWeek;
import java.time.Instant;
import java.time.LocalDate;
import java.time.LocalDateTime;
import java.time.LocalTime;
import java.time.ZoneId;
import java.time.format.DateTimeFormatter;
import java.time.format.DateTimeParseException;
import java.time.temporal.TemporalAdjusters;

/**
 * Protocol constants, status codes, and timestamp helpers matching common/protocol.h.
 */
public final class Protocol {

    private Protocol() {
    }

    public static final String DEFAULT_HOST = "127.0.0.1";
    public static final int DEFAULT_PORT = 5000;
    public static final int MAX_REQ_LINE = 16384;
    public static final int MAX_RESP_LINE = 1048576;
    public static final int CONNECT_TIMEOUT_MS = 5000;
    public static final int READ_TIMEOUT_MS = 10000;

    public static final int USERNAME_MIN = 3;
    public static final int USERNAME_MAX = 32;
    public static final int PASSWORD_MIN = 6;
    public static final int PASSWORD_MAX = 64;
    public static final int DISPLAY_NAME_MAX = 100;
    public static final int MINUTES_MAX = 2000;
    public static final int MAX_GROUP_SIZE = 50;

    // Protocol response codes (matching common/protocol.h)
    public static final int CODE_OK = 200;
    public static final int CODE_BAD_REQUEST = 400;
    public static final int CODE_WRONG_STATE = 401;
    public static final int CODE_BAD_CREDENTIALS = 402;
    public static final int CODE_FORBIDDEN = 403;
    public static final int CODE_NOT_FOUND = 404;
    public static final int CODE_USERNAME_TAKEN = 409;
    public static final int CODE_ALREADY_LOGGED_IN = 410;
    public static final int CODE_SLOT_FULL = 411;
    public static final int CODE_SLOT_OVERLAP = 412;
    public static final int CODE_SLOT_HAS_BOOKINGS = 413;
    public static final int CODE_MODE_NOT_ALLOWED = 414;
    public static final int CODE_BOOKING_OVERLAP = 415;
    public static final int CODE_ALREADY_BOOKED = 416;
    public static final int CODE_TOO_LATE = 417;
    public static final int CODE_MEETING_NOT_STARTED = 418;
    public static final int CODE_TIME_IN_PAST = 419;
    public static final int CODE_INTERNAL_ERROR = 500;

    public static final DateTimeFormatter DATE_FMT = DateTimeFormatter.ofPattern("yyyy-MM-dd");
    public static final DateTimeFormatter TIME_FMT = DateTimeFormatter.ofPattern("HH:mm");
    public static final DateTimeFormatter DATETIME_FMT = DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm");
    public static final DateTimeFormatter DAY_DATETIME_FMT = DateTimeFormatter.ofPattern("EEE, yyyy-MM-dd HH:mm");

    public static String describeCode(int code) {
        switch (code) {
            case CODE_OK:                  return "OK";
            case CODE_BAD_REQUEST:         return "Invalid request or field";
            case CODE_WRONG_STATE:         return "Invalid session state (please login again)";
            case CODE_BAD_CREDENTIALS:     return "Wrong username or password";
            case CODE_FORBIDDEN:           return "Permission denied";
            case CODE_NOT_FOUND:           return "Resource not found";
            case CODE_USERNAME_TAKEN:      return "Username already exists";
            case CODE_ALREADY_LOGGED_IN:   return "Account is already logged in on another client";
            case CODE_SLOT_FULL:           return "This slot is full";
            case CODE_SLOT_OVERLAP:        return "Slot overlaps with an existing slot";
            case CODE_SLOT_HAS_BOOKINGS:   return "Cannot edit a slot that already has active bookings";
            case CODE_MODE_NOT_ALLOWED:    return "Booking mode is not allowed for this slot";
            case CODE_BOOKING_OVERLAP:     return "You already have another meeting during this time";
            case CODE_ALREADY_BOOKED:      return "You have already booked this slot";
            case CODE_TOO_LATE:            return "Too late to cancel this booking";
            case CODE_MEETING_NOT_STARTED: return "Meeting has not started yet";
            case CODE_TIME_IN_PAST:        return "Selected time is in the past";
            case CODE_INTERNAL_ERROR:      return "Internal server error";
            default:                       return "Error code " + code;
        }
    }

    public static String formatTimestamp(long epochSec) {
        if (epochSec <= 0) return "-";
        LocalDateTime ldt = LocalDateTime.ofInstant(Instant.ofEpochSecond(epochSec), ZoneId.systemDefault());
        return DATETIME_FMT.format(ldt);
    }

    public static String formatRange(long startEpoch, long endEpoch) {
        LocalDateTime start = LocalDateTime.ofInstant(Instant.ofEpochSecond(startEpoch), ZoneId.systemDefault());
        LocalDateTime end = LocalDateTime.ofInstant(Instant.ofEpochSecond(endEpoch), ZoneId.systemDefault());
        if (start.toLocalDate().equals(end.toLocalDate())) {
            return DAY_DATETIME_FMT.format(start) + " - " + TIME_FMT.format(end);
        }
        return DATETIME_FMT.format(start) + " - " + DATETIME_FMT.format(end);
    }

    public static String formatDate(long epochSec) {
        LocalDate date = Instant.ofEpochSecond(epochSec).atZone(ZoneId.systemDefault()).toLocalDate();
        return DATE_FMT.format(date);
    }

    public static String formatTime(long epochSec) {
        LocalTime time = Instant.ofEpochSecond(epochSec).atZone(ZoneId.systemDefault()).toLocalTime();
        return TIME_FMT.format(time);
    }

    public static long toEpochSecond(LocalDate date, LocalTime time) {
        return LocalDateTime.of(date, time).atZone(ZoneId.systemDefault()).toEpochSecond();
    }

    public static long startOfDayEpoch(LocalDate date) {
        return date.atStartOfDay(ZoneId.systemDefault()).toEpochSecond();
    }

    public static LocalDate parseDate(String text) throws DateTimeParseException {
        return LocalDate.parse(text.trim(), DATE_FMT);
    }

    public static LocalTime parseTime(String text) throws DateTimeParseException {
        return LocalTime.parse(text.trim(), TIME_FMT);
    }

    public static LocalDate mondayOf(LocalDate date) {
        return date.with(TemporalAdjusters.previousOrSame(DayOfWeek.MONDAY));
    }

    public static String meetingPhase(long startEpoch, long endEpoch) {
        long now = Instant.now().getEpochSecond();
        if (now < startEpoch) return "Upcoming";
        if (now <= endEpoch) return "Ongoing";
        return "Past";
    }
}
