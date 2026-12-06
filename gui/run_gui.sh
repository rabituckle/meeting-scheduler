#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SRC_DIR="$SCRIPT_DIR/src"
BUILD_DIR="$SCRIPT_DIR/build"

# Automatically locate javac / java on macOS (Homebrew OpenJDK) or standard PATH
if [ -x "/opt/homebrew/opt/openjdk/bin/javac" ]; then
    JAVAC="/opt/homebrew/opt/openjdk/bin/javac"
    JAVA="/opt/homebrew/opt/openjdk/bin/java"
    JAR="/opt/homebrew/opt/openjdk/bin/jar"
elif command -v javac >/dev/null 2>&1; then
    JAVAC="$(command -v javac)"
    JAVA="$(command -v java)"
    JAR="$(command -v jar)"
else
    echo "[ERROR] javac not found. Install OpenJDK first (e.g. brew install openjdk)." >&2
    exit 1
fi

mkdir -p "$BUILD_DIR"

echo "[BUILD] Compiling Java Swing GUI..."
"$JAVAC" -encoding UTF-8 -d "$BUILD_DIR" "$SRC_DIR"/*.java

if [ "${1:-}" = "--jar" ]; then
    "$JAR" cfe "$BUILD_DIR/meeting-gui.jar" Main -C "$BUILD_DIR" .
    echo "[OK] Built portable JAR: $BUILD_DIR/meeting-gui.jar"
    echo "Run anywhere with: java -jar gui/build/meeting-gui.jar [host] [port]"
    exit 0
fi

echo "[RUN] Launching Meeting Scheduler GUI..."
exec "$JAVA" -cp "$BUILD_DIR" Main "$@"
