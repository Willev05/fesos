/* File: fs.c */
/* Copyright (C) 2026 William Lévesque */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#define CURRENT_LOG_SYS LOG_SYS_FS
#define CURRENT_LOG_NAME "fs_registry"

#include <drivers/fs/fs.h>
#include <kernel/errno.h>
#include <common/logging.h>
#include <common/stdstr.h>

fs_driver_registry_t fs_driver_registry;

/**
 * @brief Registers a driver to the file system driver registry. Allows driver to be used by vfs and partman.
 * @param driver The actual pci driver struct. 
 * @return returns 0 on success, EPERM if registry full. 
 */
int fs_driver_register(fs_driver_t *driver) {
    if (fs_driver_registry.count >= MAX_FS_DRIVERS) {
        LOG_E("Unable to register FS driver %s. Maximum FS drivers registered reached.\n", driver->name);
        return -EPERM;
    }

    //Check as well to see if name is unique, since name is used to assign vfs nodes to drivers and such.
    for (int i = 0; i < fs_driver_registry.count; i++) {
        if (driver->name == fs_driver_registry.drivers[i]->name) {
            LOG_E("Unable to register FS driver %s. FS driver of the same name is already registered.\n", driver->name);
            return -EPERM;
        }
    }

    fs_driver_registry.drivers[fs_driver_registry.count++] = driver;
    LOG_I("Registered new FS driver: %s\n", driver->name);
    return 0;
}

/**
 * @brief Probe the drive with every fs we know. If found, write its name as a hint to drive->model_string.
 */
void fs_probe(lbd_logical_drive_t *logical_drive) {
    for (int i = 0; i < fs_driver_registry.count; i++) {
        if (fs_driver_registry.drivers[i]->probe(logical_drive)) {
            LOG_I("Probe found file system %s match for partition name %s.\n", fs_driver_registry.drivers[i]->name, logical_drive->name);
            str_ncpy(fs_driver_registry.drivers[i]->name, logical_drive->model_string, str_len(fs_driver_registry.drivers[i]->name));
            break;
        } 
    }
}