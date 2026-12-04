
CC = gcc

CFLAGS = -Wall -Wextra -g -std=c11 -I.
THREAD_FLAGS = -pthread

BACKEND ?= postgres

# =========================================================
# MAIN APPLICATION (CP1 - CP3)
# =========================================================

COMMON_SRCS = \
	main.c \
	src/services.c \
	src/ui.c \
	src/utils.c \
	src/password.c

ifeq ($(BACKEND),memory)
	STORE_SRC = src/store_memory.c
	MAIN_LDLIBS = -lcrypt

else ifeq ($(BACKEND),postgres)
	CFLAGS += -I$(shell pg_config --includedir)
	STORE_SRC = src/store_postgres.c
	MAIN_LDLIBS = -lpq -lcrypt

else
	$(error BACKEND must be memory or postgres)
endif

MAIN_SRCS = $(COMMON_SRCS) $(STORE_SRC)

# =========================================================
# SERVER APPLICATION (CP6 - CP7)
# =========================================================

SERVER_SRCS = \
	server/main.c \
	server/net.c \
	server/session.c \
	server/dispatcher.c \
	server/handlers_auth.c \
    server/handlers_slots.c \
	server/handlers_booking.c \
	server/handlers_schedule.c \
	server/handlers_minutes.c \
	server/handlers_history.c \
	common/framing.c \
	common/protocol_json.c \
	src/services.c \
	src/password.c \
	src/utils.c \
	$(STORE_SRC)

SERVER_LDLIBS = $(MAIN_LDLIBS) -lcjson $(THREAD_FLAGS)

# =========================================================
# CLIENT APPLICATION
# =========================================================

CLIENT_SRCS = \
	client/main.c \
	common/framing.c \
	common/protocol_json.c

CLIENT_LDLIBS = -lcjson

# =========================================================
# BUILD TARGETS
# =========================================================

.PHONY: all main server client clean

all: main

main: $(MAIN_SRCS)
	$(CC) $(CFLAGS) -o $@ $(MAIN_SRCS) $(MAIN_LDLIBS)

server: server_app

server_app: $(SERVER_SRCS)
	$(CC) $(CFLAGS) -o $@ $(SERVER_SRCS) $(SERVER_LDLIBS)

client: client_app

client_app: $(CLIENT_SRCS)
	$(CC) $(CFLAGS) -o $@ $(CLIENT_SRCS) $(CLIENT_LDLIBS)
# =========================================================
# CLEAN
# =========================================================

clean:
	rm -f main
	rm -f server_app client_app
