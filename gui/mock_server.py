#!/usr/bin/env python3
"""
Local mock TCP server for developing and testing the Java Swing GUI on macOS
without needing Linux/PostgreSQL/Docker.

Implements 100% of the C Meeting Scheduler protocol (newline-delimited JSON on port 5000),
all 12 commands, session rules, locking, and exact response codes from common/protocol.h.

Pre-seeded accounts (password for all: 123456):
  - teacher01 (Dr. Nguyen Van A, role=teacher)
  - student01 (Tran Van C, role=student)
  - student02 (Le Thi D, role=student)
"""

import json
import re
import socket
import sys
import threading
import time

HOST = "0.0.0.0"
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 5000

USERNAME_RE = re.compile(r"^[A-Za-z0-9_.]{3,32}$")

lock = threading.Lock()
active_user_ids = set()

users = {}       # id -> dict
slots = {}       # id -> dict
bookings = {}    # id -> dict
minutes_map = {} # booking_id -> dict

next_user_id = 1
next_slot_id = 1
next_booking_id = 1


def seed_data():
    global next_user_id, next_slot_id, next_booking_id
    now = int(time.time())

    # Users
    t1 = {"id": 1, "username": "teacher01", "password": "123456", "name": "Dr. Nguyen Van A", "role": "teacher"}
    s1 = {"id": 2, "username": "student01", "password": "123456", "name": "Tran Van C", "role": "student"}
    s2 = {"id": 3, "username": "student02", "password": "123456", "name": "Le Thi D", "role": "student"}
    users[1], users[2], users[3] = t1, s1, s2
    next_user_id = 4

    # Slot 1: Past meeting (2 hours ago -> 1 hour ago) with student01 + minutes
    slots[1] = {"id": 1, "teacher_id": 1, "start_time": now - 7200, "end_time": now - 3600, "type": "individual", "max_size": 1}
    bookings[1] = {"id": 1, "slot_id": 1, "student_id": 2, "mode": "individual", "status": "active", "created_at": now - 10000}
    minutes_map[1] = {"booking_id": 1, "content": "Reviewed TCP socket architecture and approved JSON framing design.", "updated_at": now - 3500}

    # Slot 2: Ongoing meeting (started 15 mins ago -> ends in 45 mins) with student02 (no minutes yet)
    slots[2] = {"id": 2, "teacher_id": 1, "start_time": now - 900, "end_time": now + 2700, "type": "group", "max_size": 4}
    bookings[2] = {"id": 2, "slot_id": 2, "student_id": 3, "mode": "group", "status": "active", "created_at": now - 5000}

    # Slot 3: Future individual slot (+2h -> +3h)
    slots[3] = {"id": 3, "teacher_id": 1, "start_time": now + 7200, "end_time": now + 10800, "type": "individual", "max_size": 1}

    # Slot 4: Future group slot (+4h -> +5h, max 5)
    slots[4] = {"id": 4, "teacher_id": 1, "start_time": now + 14400, "end_time": now + 18000, "type": "group", "max_size": 5}

    # Slot 5: Future both slot (+1 day)
    slots[5] = {"id": 5, "teacher_id": 1, "start_time": now + 86400, "end_time": now + 90000, "type": "both", "max_size": 4}

    next_slot_id = 6
    next_booking_id = 3


def overlaps(s1, e1, s2, e2):
    return s1 < e2 and e1 > s2


def active_bookings_for_slot(slot_id):
    return [b for b in bookings.values() if b["slot_id"] == slot_id and b["status"] == "active"]


def locked_mode_for_slot(slot_id):
    act = sorted(active_bookings_for_slot(slot_id), key=lambda b: b["created_at"])
    return (True, act[0]["mode"]) if act else (False, None)


def make_resp(cmd, req_id, code, data):
    return {"type": cmd, "req_id": req_id, "code": code, "data": data}


def make_err(cmd, req_id, code, msg):
    return make_resp(cmd, req_id, code, {"msg": msg})


def handle_request(session, req):
    global next_user_id, next_slot_id, next_booking_id

    cmd = req.get("type")
    req_id = req.get("req_id")
    data = req.get("data")

    if not isinstance(cmd, str) or not cmd or not isinstance(req_id, int) or req_id < 1 or not isinstance(data, dict):
        return None

    known = {
        "REGISTER", "LOGIN", "LOGOUT", "LIST_SLOTS", "BOOK", "CANCEL",
        "VIEW_WEEK", "CREATE_SLOT", "EDIT_SLOT", "VIEW_DAY", "ADD_MINUTES", "HISTORY",
        "LIST_CANCELLATIONS"
    }
    if cmd not in known:
        return make_err(cmd, req_id, 400, "Unknown command")

    # Access / state checks matching server/dispatcher.c
    if cmd in ("REGISTER", "LOGIN"):
        if session["state"] != "CONNECTED":
            return make_err(cmd, req_id, 401, "Invalid session state")
    elif cmd == "LOGOUT":
        if session["state"] == "CONNECTED":
            return make_err(cmd, req_id, 401, "Invalid session state")
    else:
        if session["state"] == "CONNECTED":
            return make_err(cmd, req_id, 401, "Invalid session state")
        if cmd in ("BOOK", "CANCEL", "VIEW_WEEK") and session["role"] != "student":
            return make_err(cmd, req_id, 403, "Permission denied")
        if cmd in ("CREATE_SLOT", "EDIT_SLOT", "VIEW_DAY", "ADD_MINUTES",
                   "HISTORY", "LIST_CANCELLATIONS") and session["role"] != "teacher":
            return make_err(cmd, req_id, 403, "Permission denied")

    now = int(time.time())

    with lock:
        if cmd == "REGISTER":
            uname = data.get("username")
            pwd = data.get("password")
            name = data.get("name")
            role = data.get("role")
            if not all(isinstance(x, str) for x in (uname, pwd, name, role)):
                return make_err(cmd, req_id, 400, "Missing or invalid registration fields")
            if not USERNAME_RE.match(uname) or not (6 <= len(pwd) <= 64) or not (1 <= len(name.encode()) <= 100):
                return make_err(cmd, req_id, 400, "Registration field out of range")
            if role not in ("student", "teacher"):
                return make_err(cmd, req_id, 400, "Invalid role")
            if any(u["username"].lower() == uname.lower() for u in users.values()):
                return make_err(cmd, req_id, 409, "Username already exists")
            uid = next_user_id
            next_user_id += 1
            users[uid] = {"id": uid, "username": uname, "password": pwd, "name": name, "role": role}
            return make_resp(cmd, req_id, 200, {"user_id": uid})

        if cmd == "LOGIN":
            uname = data.get("username")
            pwd = data.get("password")
            if not isinstance(uname, str) or not isinstance(pwd, str):
                return make_err(cmd, req_id, 400, "Missing or invalid login fields")
            if not USERNAME_RE.match(uname) or not (6 <= len(pwd) <= 64):
                return make_err(cmd, req_id, 400, "Invalid login fields")
            user = next((u for u in users.values() if u["username"].lower() == uname.lower()), None)
            if not user or user["password"] != pwd:
                return make_err(cmd, req_id, 402, "Invalid username or password")
            if user["id"] in active_user_ids:
                return make_err(cmd, req_id, 410, "Account is already logged in")
            active_user_ids.add(user["id"])
            session["state"] = "TEACHER" if user["role"] == "teacher" else "STUDENT"
            session["user_id"] = user["id"]
            session["role"] = user["role"]
            return make_resp(cmd, req_id, 200, {
                "user_id": user["id"],
                "username": user["username"],
                "name": user["name"],
                "role": user["role"],
            })

        if cmd == "LOGOUT":
            active_user_ids.discard(session["user_id"])
            session["state"] = "CONNECTED"
            session["user_id"] = None
            session["role"] = None
            return make_resp(cmd, req_id, 200, {})

        if cmd == "LIST_SLOTS":
            out = []
            for s in sorted(slots.values(), key=lambda x: x["start_time"]):
                if s["start_time"] <= now:
                    continue
                act = active_bookings_for_slot(s["id"])
                if len(act) >= s["max_size"]:
                    continue
                if session["role"] == "teacher" and s["teacher_id"] != session["user_id"]:
                    continue
                is_locked, lmode = locked_mode_for_slot(s["id"])
                out.append({
                    "slot_id": s["id"],
                    "teacher_name": users[s["teacher_id"]]["name"],
                    "start_time": s["start_time"],
                    "end_time": s["end_time"],
                    "type": s["type"],
                    "max_size": s["max_size"],
                    "active_count": len(act),
                    "mode_locked": is_locked,
                    "locked_mode": lmode,
                })
            return make_resp(cmd, req_id, 200, {"slots": out})

        if cmd == "CREATE_SLOT":
            st, en, tp, ms = data.get("start_time"), data.get("end_time"), data.get("type"), data.get("max_size")
            if not all(isinstance(x, int) for x in (st, en, ms)) or tp not in ("individual", "group", "both"):
                return make_err(cmd, req_id, 400, "Invalid slot fields")
            if (tp == "individual" and ms != 1) or (tp in ("group", "both") and not (2 <= ms <= 50)):
                return make_err(cmd, req_id, 400, "Invalid slot capacity or type")
            if st >= en:
                return make_err(cmd, req_id, 400, "Start time must be before end time")
            if st <= now:
                return make_err(cmd, req_id, 419, "Cannot create a slot in the past")
            for other in slots.values():
                if other["teacher_id"] == session["user_id"] and overlaps(st, en, other["start_time"], other["end_time"]):
                    return make_err(cmd, req_id, 412, "Slot overlaps another slot")
            sid = next_slot_id
            next_slot_id += 1
            slots[sid] = {"id": sid, "teacher_id": session["user_id"], "start_time": st, "end_time": en, "type": tp, "max_size": ms}
            return make_resp(cmd, req_id, 200, {"slot_id": sid})

        if cmd == "EDIT_SLOT":
            sid = data.get("slot_id")
            st, en, tp, ms = data.get("start_time"), data.get("end_time"), data.get("type"), data.get("max_size")
            if not all(isinstance(x, int) for x in (sid, st, en, ms)) or tp not in ("individual", "group", "both"):
                return make_err(cmd, req_id, 400, "Invalid slot fields")
            if (tp == "individual" and ms != 1) or (tp in ("group", "both") and not (2 <= ms <= 50)):
                return make_err(cmd, req_id, 400, "Invalid slot capacity or type")
            if st >= en:
                return make_err(cmd, req_id, 400, "Start time must be before end time")
            if st <= now:
                return make_err(cmd, req_id, 419, "Cannot set a slot in the past")
            target = slots.get(sid)
            if not target:
                return make_err(cmd, req_id, 404, "Slot not found")
            if target["teacher_id"] != session["user_id"]:
                return make_err(cmd, req_id, 403, "You do not own this slot")
            if active_bookings_for_slot(sid):
                return make_err(cmd, req_id, 413, "Cannot edit a slot with active bookings")
            for other in slots.values():
                if other["teacher_id"] == session["user_id"] and other["id"] != sid and overlaps(st, en, other["start_time"], other["end_time"]):
                    return make_err(cmd, req_id, 412, "Slot overlaps another slot")
            target.update({"start_time": st, "end_time": en, "type": tp, "max_size": ms})
            return make_resp(cmd, req_id, 200, {"slot_id": sid})

        if cmd == "BOOK":
            sid, mode = data.get("slot_id"), data.get("mode")
            if not isinstance(sid, int) or sid <= 0 or mode not in ("individual", "group"):
                return make_err(cmd, req_id, 400, "Invalid booking fields")
            slot = slots.get(sid)
            if not slot:
                return make_err(cmd, req_id, 404, "Slot not found")
            if now >= slot["start_time"]:
                return make_err(cmd, req_id, 419, "Slot booking time has passed")
            if slot["type"] == "individual" and mode != "individual":
                return make_err(cmd, req_id, 414, "Booking mode is not allowed")
            if slot["type"] == "group" and mode != "group":
                return make_err(cmd, req_id, 414, "Booking mode is not allowed")
            act = active_bookings_for_slot(sid)
            if slot["type"] == "both":
                is_locked, lmode = locked_mode_for_slot(sid)
                if is_locked and lmode != mode:
                    return make_err(cmd, req_id, 414, "Booking mode is not allowed")
            if mode == "individual" and len(act) > 0:
                return make_err(cmd, req_id, 411, "Slot is full")
            if len(act) >= slot["max_size"]:
                return make_err(cmd, req_id, 411, "Slot is full")
            for b in bookings.values():
                if b["student_id"] == session["user_id"] and b["status"] == "active":
                    if b["slot_id"] == sid:
                        return make_err(cmd, req_id, 416, "Student already booked this slot")
                    other_slot = slots[b["slot_id"]]
                    if overlaps(slot["start_time"], slot["end_time"], other_slot["start_time"], other_slot["end_time"]):
                        return make_err(cmd, req_id, 415, "Booking overlaps with another schedule")
            bid = next_booking_id
            next_booking_id += 1
            bookings[bid] = {
                "id": bid, "slot_id": sid, "student_id": session["user_id"],
                "mode": mode, "status": "active", "created_at": now
            }
            return make_resp(cmd, req_id, 200, {"booking_id": bid})

        if cmd == "CANCEL":
            bid = data.get("booking_id")
            if not isinstance(bid, int) or bid <= 0:
                return make_err(cmd, req_id, 400, "Missing or invalid booking_id")
            b = bookings.get(bid)
            if not b or b["student_id"] != session["user_id"] or b["status"] != "active":
                return make_err(cmd, req_id, 404, "Booking not found")
            slot = slots[b["slot_id"]]
            if now >= slot["start_time"]:
                return make_err(cmd, req_id, 417, "Booking can no longer be cancelled")
            b.update({
                "status": "cancelled", "cancelled_at": now,
                "cancelled_slot_start": slot["start_time"],
                "cancelled_slot_end": slot["end_time"],
            })
            return make_resp(cmd, req_id, 200, {"booking_id": bid})

        if cmd == "LIST_CANCELLATIONS":
            items = [{
                "booking_id": b["id"],
                "slot_id": b["slot_id"],
                "student_id": b["student_id"],
                "student_name": users[b["student_id"]]["name"],
                "start_time": b.get("cancelled_slot_start"),
                "end_time": b.get("cancelled_slot_end"),
                "cancelled_at": b["cancelled_at"],
            } for b in bookings.values()
                if b["status"] == "cancelled" and slots[b["slot_id"]]["teacher_id"] == session["user_id"]]
            items.sort(key=lambda item: (item["cancelled_at"], item["booking_id"]), reverse=True)
            return make_resp(cmd, req_id, 200, {
                "cancellations": items[:200], "truncated": len(items) > 200,
            })

        if cmd == "VIEW_WEEK":
            st, en = data.get("start_time"), data.get("end_time")
            if not isinstance(st, int) or not isinstance(en, int) or st < 0 or st >= en:
                return make_err(cmd, req_id, 400, "Invalid schedule time range")
            items = []
            for b in bookings.values():
                if b["student_id"] != session["user_id"] or b["status"] != "active":
                    continue
                s = slots[b["slot_id"]]
                if overlaps(s["start_time"], s["end_time"], st, en):
                    items.append({
                        "booking_id": b["id"],
                        "slot_id": s["id"],
                        "teacher_name": users[s["teacher_id"]]["name"],
                        "start_time": s["start_time"],
                        "end_time": s["end_time"],
                        "slot_type": s["type"],
                        "mode": b["mode"],
                    })
            items.sort(key=lambda x: x["start_time"])
            return make_resp(cmd, req_id, 200, {"count": len(items), "bookings": items})

        if cmd == "VIEW_DAY":
            st, en = data.get("start_time"), data.get("end_time")
            if not isinstance(st, int) or not isinstance(en, int) or st < 0 or st >= en:
                return make_err(cmd, req_id, 400, "Invalid schedule time range")
            out_slots = []
            for s in sorted(slots.values(), key=lambda x: x["start_time"]):
                if s["teacher_id"] != session["user_id"] or not overlaps(s["start_time"], s["end_time"], st, en):
                    continue
                act = active_bookings_for_slot(s["id"])
                b_list = []
                for b in act:
                    m = minutes_map.get(b["id"])
                    entry = {
                        "booking_id": b["id"],
                        "student_id": b["student_id"],
                        "student_name": users[b["student_id"]]["name"],
                        "mode": b["mode"],
                        "has_minutes": m is not None,
                    }
                    if m:
                        entry["minutes"] = m["content"]
                        entry["minutes_updated_at"] = m["updated_at"]
                    b_list.append(entry)
                out_slots.append({
                    "slot_id": s["id"],
                    "start_time": s["start_time"],
                    "end_time": s["end_time"],
                    "type": s["type"],
                    "max_size": s["max_size"],
                    "active_count": len(act),
                    "bookings": b_list,
                })
            return make_resp(cmd, req_id, 200, {"count": len(out_slots), "slots": out_slots})

        if cmd == "ADD_MINUTES":
            bid, content = data.get("booking_id"), data.get("content")
            if not isinstance(bid, int) or bid <= 0 or not isinstance(content, str):
                return make_err(cmd, req_id, 400, "Missing or invalid minutes fields")
            if not (1 <= len(content.encode("utf-8")) <= 2000):
                return make_err(cmd, req_id, 400, "Invalid minutes content")
            b = bookings.get(bid)
            if not b or b["status"] != "active":
                return make_err(cmd, req_id, 404, "Active booking not found")
            s = slots[b["slot_id"]]
            if s["teacher_id"] != session["user_id"]:
                return make_err(cmd, req_id, 403, "Permission denied")
            if now < s["start_time"]:
                return make_err(cmd, req_id, 418, "Meeting has not started")
            minutes_map[bid] = {"booking_id": bid, "content": content, "updated_at": now}
            return make_resp(cmd, req_id, 200, {"booking_id": bid, "saved": True})

        if cmd == "HISTORY":
            items = []
            for b in bookings.values():
                if b["status"] != "active":
                    continue
                s = slots[b["slot_id"]]
                if s["teacher_id"] != session["user_id"] or s["start_time"] > now:
                    continue
                stu = users[b["student_id"]]
                m = minutes_map.get(b["id"])
                entry = {
                    "booking_id": b["id"],
                    "slot_id": s["id"],
                    "student_name": stu["name"],
                    "student_username": stu["username"],
                    "mode": b["mode"],
                    "start_time": s["start_time"],
                    "end_time": s["end_time"],
                    "has_minutes": m is not None,
                }
                if m:
                    entry["minutes"] = m["content"]
                    entry["minutes_updated_at"] = m["updated_at"]
                items.append(entry)
            items.sort(key=lambda x: x["start_time"], reverse=True)
            return make_resp(cmd, req_id, 200, {"count": len(items), "history": items})


def client_worker(conn, addr):
    session = {"state": "CONNECTED", "user_id": None, "role": None}
    print(f"[CONNECT] {addr[0]}:{addr[1]}", flush=True)
    try:
        rfile = conn.makefile("r", encoding="utf-8")
        for line in rfile:
            line = line.rstrip("\r\n")
            if not line:
                continue
            print(f"[RECV] {addr[0]}:{addr[1]} {line}", flush=True)
            try:
                req = json.loads(line)
            except Exception:
                break
            resp = handle_request(session, req)
            if resp is None:
                break
            out = json.dumps(resp, ensure_ascii=False, separators=(",", ":"))
            conn.sendall((out + "\n").encode("utf-8"))
            print(f"[SEND] {addr[0]}:{addr[1]} {out}", flush=True)
    except Exception as ex:
        print(f"[ERROR] {addr[0]}:{addr[1]} {ex}", flush=True)
    finally:
        with lock:
            if session["user_id"] is not None:
                active_user_ids.discard(session["user_id"])
        conn.close()
        print(f"[DISCONNECT] {addr[0]}:{addr[1]}", flush=True)


def main():
    seed_data()
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((HOST, PORT))
    srv.listen(64)
    print("==========================================", flush=True)
    print(f" Meeting Scheduler Mock TCP Server :{PORT}", flush=True)
    print(" Seed accounts (pass: 123456):", flush=True)
    print("   teacher01 | student01 | student02", flush=True)
    print("==========================================", flush=True)
    try:
        while True:
            conn, addr = srv.accept()
            t = threading.Thread(target=client_worker, args=(conn, addr), daemon=True)
            t.start()
    except KeyboardInterrupt:
        print("\nShutting down mock server.")
    finally:
        srv.close()


if __name__ == "__main__":
    main()
