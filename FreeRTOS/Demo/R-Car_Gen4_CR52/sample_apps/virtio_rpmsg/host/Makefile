# Copyright (c) 2026 Renesas Electronics Corporation
# SPDX-License-Identifier: MIT
#
# Linux userspace RPMsg client for R-Car V4H, polling mode.
#
# Native build on the target:
#     make
#
# Cross build against a Yocto SDK (see BUILD_CROSS.md):
#     . /opt/poky/<ver>/environment-setup-aarch64-poky-linux
#     ./scripts/build_deps.sh
#     make PREFIX=$PWD/out/sysroot/usr
#
# Cross build against a plain toolchain:
#     ./scripts/build_deps.sh          # with CROSS_COMPILE set
#     make CROSS_COMPILE=aarch64-linux-gnu- PREFIX=$PWD/out/sysroot/usr

PROGRAM   := rpmsg_v4h_client

CROSS_COMPILE ?=
CC        ?= $(CROSS_COMPILE)gcc
SYSROOT   ?=

SRC_DIR   := src
INC_DIR   := include
OBJ_DIR   := build

SRCS      := $(SRC_DIR)/main.c \
             $(SRC_DIR)/helper.c \
             $(SRC_DIR)/platform_info.c \
             $(SRC_DIR)/rcar_v4h_rproc.c

OBJS      := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))
DEPS      := $(OBJS:.o=.d)

WARNINGS  := -Wall -Wextra -Wshadow -Wpointer-arith -Wcast-align \
             -Wstrict-prototypes -Wmissing-prototypes -Wundef

CFLAGS    ?= -O2 -g
CFLAGS    += -std=gnu11 $(WARNINGS) -I$(INC_DIR) -MMD -MP
LDFLAGS   ?=

# libmetal's Linux backend pulls in libsysfs (find_package(LibSysFS REQUIRED)),
# librt and pthread.  They are only strictly needed when libmetal is linked
# statically, but naming them always is harmless and avoids a confusing
# "undefined reference to sysfs_open_attribute" at the final link.
# Override if your sysroot differs, e.g. SYS_LIBS="-lpthread".
OPENAMP_LIBS ?= -lopen_amp -lmetal
SYS_LIBS     ?= -lsysfs -lpthread -lrt
LDLIBS       := $(OPENAMP_LIBS) $(SYS_LIBS)

# PREFIX points at the staging tree scripts/build_deps.sh installed into.
# With a Yocto SDK, do NOT set SYSROOT: the SDK's CC already carries
# --sysroot and adding a second one breaks the search paths.
ifneq ($(PREFIX),)
CFLAGS    += -I$(PREFIX)/include
LDFLAGS   += -L$(PREFIX)/lib -L$(PREFIX)/lib64
endif

ifneq ($(SYSROOT),)
CFLAGS    += --sysroot=$(SYSROOT) -I$(SYSROOT)/usr/include
LDFLAGS   += --sysroot=$(SYSROOT) -L$(SYSROOT)/usr/lib -L$(SYSROOT)/usr/local/lib
endif

.PHONY: all clean install

all: $(PROGRAM)

$(PROGRAM): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

install: $(PROGRAM)
	install -d $(DESTDIR)/usr/bin
	install -m 0755 $(PROGRAM) $(DESTDIR)/usr/bin/

clean:
	$(RM) -r $(OBJ_DIR) $(PROGRAM)

-include $(DEPS)
