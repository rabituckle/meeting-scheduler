CC = gcc
CFLAGS = -Wall -Wextra -g -std=c11 -I.

TARGET = main
BACKEND ?= postgres

COMMON_SRCS = main.c src/services.c src/ui.c src/utils.c

ifeq ($(BACKEND),memory)
    STORE_SRC = src/store_memory.c
    LDLIBS =
else ifeq ($(BACKEND),postgres)
    CFLAGS += -I$(shell pg_config --includedir)
    STORE_SRC = src/store_postgres.c
    LDLIBS = -lpq
else
    $(error BACKEND must be memory or postgres)
endif

SRCS = $(COMMON_SRCS) $(STORE_SRC)

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRCS) $(LDLIBS)

clean:
	rm -f $(TARGET)

.PHONY: all clean