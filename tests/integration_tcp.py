#!/usr/bin/env python3

import json
import socket
import time
import secrets
from datetime import datetime


HOST = "127.0.0.1"
PORT = 5000
PASSWORD = "Test123456"


class TCPClient:
    def __init__(self):
        self.sock = socket.create_connection((HOST, PORT), timeout=10)
        self.file = self.sock.makefile("r", encoding="utf-8")
        self.req_id = 0

    def send(self, command, data=None):
        self.req_id += 1

        request = {
            "type": command,
            "req_id": self.req_id,
            "data": data if data is not None else {}
        }

        self.sock.sendall(
            (json.dumps(request) + "\n").encode("utf-8")
        )

        line = self.file.readline()

        if not line:
            raise RuntimeError(
                f"Server closed connection during {command}"
            )

        response = json.loads(line)

        assert response.get("type") == command, (
            f"{command}: unexpected response type: {response}"
        )

        assert response.get("req_id") == self.req_id, (
            f"{command}: req_id mismatch: {response}"
        )

        return response

    def close(self):
        try:
            self.file.close()
        finally:
            self.sock.close()


def check(response, expected_code, description):
    actual = response.get("code")

    if actual != expected_code:
        raise AssertionError(
            f"{description}: expected code {expected_code}, "
            f"got {actual}: {response}"
        )

    print(f"[PASS] {description} (code={actual})")
    return response.get("data", {})


def register(client, username, name, role):
    response = client.send("REGISTER", {
        "username": username,
        "password": PASSWORD,
        "name": name,
        "role": role
    })

    data = check(response, 200, f"REGISTER {role}")

    assert isinstance(data.get("user_id"), (int, float))
    return data["user_id"]


def login(client, username):
    response = client.send("LOGIN", {
        "username": username,
        "password": PASSWORD
    })

    data = check(response, 200, f"LOGIN {username}")

    assert data.get("username") == username
    return data


def main():
    token = secrets.token_hex(4)

    teacher_username = f"it_t_{token}"
    student_username = f"it_s_{token}"

    teacher = None
    student = None

    try:
        print("========================================")
        print(" TCP INTEGRATION TEST")
        print("========================================")
        print(f"Teacher: {teacher_username}")
        print(f"Student: {student_username}")

        # -------------------------------------------------
        # 1. Kết nối và đăng ký tài khoản
        # -------------------------------------------------

        teacher = TCPClient()
        student = TCPClient()

        teacher_id = register(
            teacher,
            teacher_username,
            "Integration Teacher",
            "teacher"
        )

        student_id = register(
            student,
            student_username,
            "Integration Student",
            "student"
        )

        assert teacher_id != student_id

        # Đăng ký trùng username phải bị từ chối.
        duplicate = teacher.send("REGISTER", {
            "username": teacher_username,
            "password": PASSWORD,
            "name": "Duplicate",
            "role": "teacher"
        })

        check(duplicate, 409, "REGISTER duplicate username")

        # -------------------------------------------------
        # 2. Đăng nhập
        # -------------------------------------------------

        login(teacher, teacher_username)
        login(student, student_username)

        # -------------------------------------------------
        # 3. LIST_SLOTS khi giáo viên chưa tạo slot
        # -------------------------------------------------

        data = check(
            teacher.send("LIST_SLOTS", {}),
            200,
            "LIST_SLOTS teacher"
        )

        assert isinstance(data.get("slots"), list)

        # -------------------------------------------------
        # 4. CREATE_SLOT
        # -------------------------------------------------

        now = int(time.time())

        # Slot thứ nhất bắt đầu sau 25 giây.
        meeting_start = now + 25
        meeting_end = meeting_start + 1800

        create_meeting = teacher.send("CREATE_SLOT", {
            "start_time": meeting_start,
            "end_time": meeting_end,
            "type": "individual",
            "max_size": 1
        })

        meeting_data = check(
            create_meeting,
            200,
            "CREATE_SLOT meeting slot"
        )

        meeting_slot_id = meeting_data["slot_id"]

        # Slot thứ hai dùng để kiểm tra EDIT_SLOT và CANCEL.
        cancel_start = now + 3600
        cancel_end = cancel_start + 1800

        create_cancel = teacher.send("CREATE_SLOT", {
            "start_time": cancel_start,
            "end_time": cancel_end,
            "type": "individual",
            "max_size": 1
        })

        cancel_data = check(
            create_cancel,
            200,
            "CREATE_SLOT cancellation slot"
        )

        cancel_slot_id = cancel_data["slot_id"]

        # -------------------------------------------------
        # 5. EDIT_SLOT
        # -------------------------------------------------

        edited_start = cancel_start + 600
        edited_end = cancel_end + 600

        edit_response = teacher.send("EDIT_SLOT", {
            "slot_id": cancel_slot_id,
            "start_time": edited_start,
            "end_time": edited_end,
            "type": "individual",
            "max_size": 1
        })

        edit_data = check(
            edit_response,
            200,
            "EDIT_SLOT"
        )

        assert edit_data["slot_id"] == cancel_slot_id

        # -------------------------------------------------
        # 6. Sinh viên xem danh sách slot
        # -------------------------------------------------

        slots_data = check(
            student.send("LIST_SLOTS", {}),
            200,
            "LIST_SLOTS student"
        )

        visible_slot_ids = {
            item["slot_id"] for item in slots_data["slots"]
        }

        assert meeting_slot_id in visible_slot_ids
        assert cancel_slot_id in visible_slot_ids

        # -------------------------------------------------
        # 7. BOOK hai slot
        # -------------------------------------------------

        meeting_booking = student.send("BOOK", {
            "slot_id": meeting_slot_id,
            "mode": "individual"
        })

        meeting_booking_data = check(
            meeting_booking,
            200,
            "BOOK meeting slot"
        )

        meeting_booking_id = meeting_booking_data["booking_id"]

        cancel_booking = student.send("BOOK", {
            "slot_id": cancel_slot_id,
            "mode": "individual"
        })

        cancel_booking_data = check(
            cancel_booking,
            200,
            "BOOK cancellation slot"
        )

        cancel_booking_id = cancel_booking_data["booking_id"]

        # -------------------------------------------------
        # 8. VIEW_WEEK
        # -------------------------------------------------

        week_data = check(
            student.send("VIEW_WEEK", {
                "start_time": meeting_start - 3600,
                "end_time": edited_end + 3600
            }),
            200,
            "VIEW_WEEK"
        )

        week_booking_ids = {
            item["booking_id"] for item in week_data["bookings"]
        }

        assert meeting_booking_id in week_booking_ids
        assert cancel_booking_id in week_booking_ids

        # -------------------------------------------------
        # 9. CANCEL
        # -------------------------------------------------

        cancel_response = student.send("CANCEL", {
            "booking_id": cancel_booking_id
        })

        check(cancel_response, 200, "CANCEL")

        # Xác nhận booking đã hủy không còn trong lịch.
        week_after_cancel = check(
            student.send("VIEW_WEEK", {
                "start_time": meeting_start - 3600,
                "end_time": edited_end + 3600
            }),
            200,
            "VIEW_WEEK after CANCEL"
        )

        remaining_ids = {
            item["booking_id"]
            for item in week_after_cancel["bookings"]
        }

        assert meeting_booking_id in remaining_ids
        assert cancel_booking_id not in remaining_ids

        check(
            student.send("LIST_CANCELLATIONS"),
            403,
            "Students cannot list teacher cancellations"
        )
        check(student.send("CANCEL", {"booking_id": cancel_booking_id}), 404, "Repeated CANCEL")
        check(teacher.send("EDIT_SLOT", {
            "slot_id": cancel_slot_id,
            "start_time": edited_start + 7200,
            "end_time": edited_end + 7200,
            "type": "individual",
            "max_size": 1
        }), 200, "EDIT_SLOT after cancellation")
        check(teacher.send("LOGOUT"), 200, "LOGOUT before checking cancellation history")
        check(teacher.send("LIST_CANCELLATIONS"), 401, "Cancellations require login")
        login(teacher, teacher_username)

        cancellations = check(
            teacher.send("LIST_CANCELLATIONS"), 200, "Read cancellations after login"
        )
        assert cancellations["truncated"] is False
        assert len(cancellations["cancellations"]) == 1
        cancellation = cancellations["cancellations"][0]
        assert cancellation["booking_id"] == cancel_booking_id
        assert cancellation["student_id"] == student_id
        assert cancellation["student_name"] == "Integration Student"
        assert cancellation["slot_id"] == cancel_slot_id
        assert cancellation["start_time"] == edited_start
        assert cancellation["end_time"] == edited_end
        assert cancellation["cancelled_at"] > 0

        other_teacher = TCPClient()
        try:
            other_username = f"it_other_{token}"
            register(other_teacher, other_username, "Other Teacher", "teacher")
            login(other_teacher, other_username)
            other_cancellations = check(
                other_teacher.send("LIST_CANCELLATIONS", {"teacher_id": teacher_id}),
                200, "A teacher cannot list another teacher's cancellations"
            )
            assert other_cancellations["cancellations"] == []
        finally:
            other_teacher.close()

        # -------------------------------------------------
        # 10. Chờ meeting bắt đầu
        # -------------------------------------------------

        wait_seconds = meeting_start + 1 - time.time()

        if wait_seconds > 0:
            print(
                f"\nWaiting {wait_seconds:.1f}s "
                "for meeting to start..."
            )
            time.sleep(wait_seconds)

        # -------------------------------------------------
        # 11. ADD_MINUTES
        # -------------------------------------------------

        minutes_content = (
            "Integration test: discussed project progress "
            "and next implementation steps."
        )

        minutes_response = teacher.send("ADD_MINUTES", {
            "booking_id": meeting_booking_id,
            "content": minutes_content
        })

        minutes_data = check(
            minutes_response,
            200,
            "ADD_MINUTES"
        )

        assert minutes_data.get("saved") is True
        assert minutes_data.get("booking_id") == meeting_booking_id

        # -------------------------------------------------
        # 12. VIEW_DAY
        # -------------------------------------------------

        day_data = check(
            teacher.send("VIEW_DAY", {
                "start_time": meeting_start - 60,
                "end_time": meeting_end + 60
            }),
            200,
            "VIEW_DAY"
        )

        day_slots = day_data.get("slots", [])

        matching_slots = [
            item for item in day_slots
            if item["slot_id"] == meeting_slot_id
        ]

        assert matching_slots, "Meeting slot missing from VIEW_DAY"

        day_bookings = matching_slots[0].get("bookings", [])

        matching_bookings = [
            item for item in day_bookings
            if item["booking_id"] == meeting_booking_id
        ]

        assert matching_bookings, "Booking missing from VIEW_DAY"

        booking_view = matching_bookings[0]

        assert booking_view["has_minutes"] is True
        assert booking_view["minutes"] == minutes_content

        print("[PASS] VIEW_DAY contains booking and minutes")

        # -------------------------------------------------
        # 13. HISTORY
        # -------------------------------------------------

        history_data = check(
            teacher.send("HISTORY", {}),
            200,
            "HISTORY"
        )

        history_items = history_data.get("history", [])

        matching_history = [
            item for item in history_items
            if item["booking_id"] == meeting_booking_id
        ]

        assert matching_history, "Booking missing from HISTORY"

        history_item = matching_history[0]

        assert history_item["student_username"] == student_username
        assert history_item["has_minutes"] is True
        assert history_item["minutes"] == minutes_content

        print("[PASS] HISTORY contains student and minutes")

        # -------------------------------------------------
        # 14. LOGOUT và kiểm tra session
        # -------------------------------------------------

        check(
            teacher.send("LOGOUT", {}),
            200,
            "LOGOUT teacher"
        )

        check(
            student.send("LOGOUT", {}),
            200,
            "LOGOUT student"
        )

        # Sau logout, command cần đăng nhập phải bị từ chối.
        check(
            teacher.send("LIST_SLOTS", {}),
            401,
            "LIST_SLOTS after teacher logout"
        )

        print("\n========================================")
        print(" ALL TCP INTEGRATION TESTS PASSED")
        print("========================================")

    finally:
        if teacher is not None:
            teacher.close()

        if student is not None:
            student.close()


if __name__ == "__main__":
    main()
