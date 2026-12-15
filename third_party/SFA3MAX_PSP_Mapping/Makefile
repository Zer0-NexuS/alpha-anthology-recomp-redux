CC ?= cc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Werror
BUILD_DIR ?= build

.PHONY: host
host: $(BUILD_DIR)/libmaxdc_pac.so

$(BUILD_DIR)/libmaxdc_pac.so: src/pac.c src/pac.h
	mkdir -p "$(BUILD_DIR)"
	$(CC) $(CFLAGS) -shared -fPIC -o "$@" src/pac.c
