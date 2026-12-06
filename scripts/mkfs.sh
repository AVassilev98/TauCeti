#!/bin/bash
set -e

CMAKE_SOURCE_DIR=$1
CMAKE_BINARY_DIR=$2

ROOTFS_IMG="$CMAKE_BINARY_DIR/rootfs.img"
PART_IMG="$CMAKE_BINARY_DIR/part1.img"

truncate -s 64M "$ROOTFS_IMG"
parted --script "$ROOTFS_IMG" mklabel msdos
parted --script "$ROOTFS_IMG" mkpart primary ext2 1MiB 100%

truncate -s 63M "$PART_IMG"
mkfs.ext2 -F -d "$CMAKE_SOURCE_DIR/filesystem" "$PART_IMG"

dd if="$PART_IMG" of="$ROOTFS_IMG" bs=1M seek=1 conv=notrunc

rm -f "$PART_IMG"
