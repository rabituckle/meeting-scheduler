#!/usr/bin/env bash
set -euo pipefail

# Runs the teammates' REAL C TCP Server inside an Ubuntu 22.04 Docker container
# using BACKEND=memory (no PostgreSQL setup needed on macOS).
# Inside the container, server_app always listens on port 5000.
# On macOS, port 5000 is often occupied by AirPlay Receiver, so this script
# automatically falls back to host port 5001 (or uses the port you pass as $1).

REPO_DIR="$(cd "$(dirname "$0")/.." && pwd)"

if ! command -v docker >/dev/null 2>&1; then
    echo "[ERROR] Docker is not installed." >&2
    exit 1
fi

# Remove any leftover server container from a previous run
docker rm -f meeting-scheduler-server >/dev/null 2>&1 || true

HOST_PORT="${1:-}"
if [ -z "$HOST_PORT" ]; then
    if python3 -c "import socket; s=socket.socket(); s.bind(('0.0.0.0', 5000)); s.close()" 2>/dev/null; then
        HOST_PORT=5000
    else
        HOST_PORT=5001
        echo "[INFO] Port 5000 is already in use on macOS (usually AirPlay Receiver)."
        echo "[INFO] Automatically mapping host port 5001 -> container C server port 5000."
    fi
fi

echo "[DOCKER] Starting Ubuntu 22.04 container to build & run real C server_app..."
echo "[DOCKER] Connect your GUI to: 127.0.0.1 : $HOST_PORT"
echo "[DOCKER] Quick launch GUI:    ./gui/run_gui.sh 127.0.0.1 $HOST_PORT"
echo "[INFO] Press Ctrl+C to stop the server."

exec docker run --rm --init -it \
    --name meeting-scheduler-server \
    -p "${HOST_PORT}:5000" \
    -v "$REPO_DIR:/workspace" \
    -w /workspace \
    ubuntu:22.04 \
    bash -c '
        set -e
        apt-get update -qq
        apt-get install -y -qq gcc make libcjson-dev >/dev/null
        gcc -Wall -Wextra -g -std=c11 -I. -o /tmp/server_app_docker \
            server/main.c server/net.c server/session.c server/dispatcher.c \
            server/handlers_auth.c server/handlers_slots.c server/handlers_booking.c \
            server/handlers_schedule.c server/handlers_minutes.c server/handlers_history.c \
            common/framing.c common/protocol_json.c \
            src/services.c src/password.c src/utils.c src/store_memory.c \
            -lcrypt -lcjson -pthread
        echo "[DOCKER] Compiled real C server_app (BACKEND=memory). Running..."
        exec /tmp/server_app_docker
    '
