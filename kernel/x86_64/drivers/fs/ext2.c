/* File: ext2.c */
/* Copyright (C) 2026 William Lévesque */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#define CURRENT_LOG_SYS LOG_SYS_FS
#define CURRENT_LOG_NAME "ext2"

#include <common/logging.h>
#include <drivers/fs/fs.h>
#include <memory/kmalloc.h>
#include <common/stdstr.h>

typedef struct {
    uint32_t total_inodes;
    uint32_t total_blocks;
    uint32_t total_superuser_blocks;
    uint32_t unallocated_blocks;
    uint32_t unallocated_inodes;
    uint32_t superblock_start_block_number;
    uint32_t log_block_size; //log2(block size) - 10. (In other words, the number to shift 1,024 to the left by to obtain the block size) 
    uint32_t log_fragment_size; //log2 (fragment size) - 10. (In other words, the number to shift 1,024 to the left by to obtain the fragment size) 
    uint32_t blocks_per_block_group;
    uint32_t fragments_per_block_group;
    uint32_t inodes_per_block_group;
    uint32_t last_mount_time; //POSIX time
    uint32_t last_written_time; //POSIX time
    uint16_t mounts_since_fsck; //Number of times the volume has been mounted since its last consistency check
    uint16_t mounts_allowed_before_fsck; //Number of mounts allowed before a consistency check (fsck) must be done 
    uint16_t ext2_sig;
    uint16_t fs_state; //File system state (1: fs is clean, 2: fs has errors)
    uint16_t error_handling; //What to do when an error is detected (1: Ignore, 2: Remount fs as Read-Only, 3: Kernel panic)
    uint16_t version_minor; //Minor portion of version (combine with Major portion below to construct full version field) 
    uint32_t last_consistency_check; //POSIX time of last consistency check (fsck) 
    uint32_t forced_fsck_interval; //Interval (in POSIX time) between forced consistency checks (fsck) 
    uint32_t os_id; //Operating system ID from which the filesystem on this volume was created (0: Linux, 1: GNU HURD, etc idk man)
    uint32_t version_major; //Major portion of version (combine with Minor portion above to construct full version field) 
    uint16_t reserved_blocks_uid; //User ID that can use reserved blocks 
    uint16_t reserved_blocks_gid; //Group ID that can use reserved blocks 

    //Fields after this message are only present if Major version is >= 1.

    uint32_t first_non_reserved_inode; 
    uint16_t inode_struct_size_bytes;
    uint16_t superblock_backup_start_block; //Block group that this superblock is part of (if backup copy) 
    uint32_t optional_features; //Check below. Optional for driver to support, but can offer gains.
    //0x0001 	Preallocate some number of (contiguous?) blocks (see byte 205 in the superblock) to a directory when creating a new one (to reduce fragmentation?)
    //0x0002 	AFS server inodes exist
    //0x0004 	File system has a journal (Ext3)
    //0x0008 	Inodes have extended attributes
    //0x0010 	File system can resize itself for larger partitions
    //0x0020 	Directories use hash index 
    uint32_t required_features; //Check below. Required for driver to support to r/w to partition.
    //0x0001 	Compression is used
    //0x0002 	Directory entries contain a type field
    //0x0004 	File system needs to replay its journal
    //0x0008 	File system uses a journal device 
    uint32_t required_features_for_write; //Check below. Required for driver to write. If driver missing one of them, mount as read only.
    //0x0001 	Sparse superblocks and group descriptor tables
    //0x0002 	File system uses a 64-bit file size
    //0x0004 	Directory contents are stored in the form of a Binary Tree
    uint64_t fs_guid_low;
    uint64_t fs_guid_high; //File system ID (what is output by blkid) is 16 bytes. Assume little-endian.
    char volume_name[16]; //Volume name (C-style string: characters terminated by a 0 byte) 
    char last_mount_path[64]; //Path volume was last mounted to (C-style string: characters terminated by a 0 byte) 
    uint32_t compression_algorithm;
    uint8_t blocks_to_preallocate_files; //Number of blocks to preallocate for files 
    uint8_t blocks_to_preallocate_dirs; //Number of blocks to preallocate for directories 
    uint16_t unused0;
    uint64_t journal_guid_low;
    uint64_t journal_guid_high; //Journal ID (what is output by blkid) is 16 bytes. Assume little-endian.
    uint32_t journal_inode;
    uint32_t journal_device;
    uint32_t orphan_inode_head; //Head of orphan inode list 
} __attribute__((packed)) superblock_t;

static int ext2_probe(lbd_logical_drive_t *drive);

/**
 * @brief Initialize the ext2 and registers it with the fs registry.
 */
void ext2_init() {
    //Create new fs driver.
    fs_driver_t *fs_driver = (fs_driver_t *)kmalloc(sizeof(fs_driver_t));
    if (!fs_driver) {
        LOG_E("Could not init ext2 due to malloc error.\n");
        return;
    }
    str_ncpy("ext2", fs_driver->name, 5);
    fs_driver->operations = NULL;
    fs_driver->probe = ext2_probe;
    fs_driver_register(fs_driver);
}

/**
 * @brief Probe the drive for ext2 partition.
 * @param drive A pointer to the logical drive to probe.
 * @return 0 if false (not ext2) and 1 if true (is ext2).
 */
static int ext2_probe(lbd_logical_drive_t *drive) {
    uint32_t sector_size = drive->device_info.logical_sector_size_bytes;
    //We need to figure out how many sectors to copy, and what address to start at. 
    //Superblock will start at byte 1024 from the start, and be 1024 bytes long. start_LBA can represent both LBA and sector count.
    uint32_t start_LBA = 1024 / sector_size;
    superblock_t *superblock = (superblock_t*)kmalloc(1024);

    if (!superblock) {
        LOG_E("kmalloc error when allocating for superblock. Cannot probe for ext2.\n");
    }

    int read_ret = lbd_read(drive, start_LBA, start_LBA, superblock);
    if (read_ret) {
        LOG_E("Read error. Cannot read superblock. Cannot probe for ext2.\n");
        goto cleanup;
    }

    if (superblock->ext2_sig == 0xef53) return 1;
    else return 0;

cleanup:
    kfree(superblock);
    return 0;
}