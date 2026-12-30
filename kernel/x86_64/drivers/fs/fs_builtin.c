/* File: fs_builtin.c */
/* Copyright (C) 2026 William Lévesque */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <drivers/fs/ext2.h>

void fs_builtin_init() {
    ext2_init();
}