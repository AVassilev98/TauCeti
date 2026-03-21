#!/bin/bash
set -euo pipefail

# Usage: ./mkfs_mac.sh <CMAKE_SOURCE_DIR> <CMAKE_BINARY_DIR> [SIZE_MB]
CMAKE_SOURCE_DIR=${1:?need CMAKE_SOURCE_DIR}
CMAKE_BINARY_DIR=${2:?need CMAKE_BINARY_DIR}
SIZE_MB=${3:-64}                 # default 64 MB

IMG="$CMAKE_BINARY_DIR/rootfs.img"
SRC="$CMAKE_SOURCE_DIR/filesystem"

SFDISK=/opt/homebrew/opt/util-linux/sbin/sfdisk

check_bin() {
    if ! command -v "$1" >/dev/null 2>&1 && [ ! -x "$1" ]; then
        echo "Error: $1 not found in PATH." >&2
        echo "Please install it (e.g. brew install util-linux genext2fs)." >&2
        exit 1
    fi
}
check_bin "$SFDISK"
check_bin genext2fs

PARTITION_OFFSET_SECTORS=2048
PARTITION_OFFSET_BYTES=$(( PARTITION_OFFSET_SECTORS * 512 ))
PARTITION_SIZE_KB=$(( (SIZE_MB * 1024) - (PARTITION_OFFSET_BYTES / 1024) ))

mkdir -p "$CMAKE_BINARY_DIR"

echo "Creating ${SIZE_MB}MB disk image: $IMG"
echo "Source directory: $SRC"

# 1. Create blank disk image
dd if=/dev/zero of="$IMG" bs=1M count="$SIZE_MB" 2>/dev/null

# 2. Write MBR partition table: one Linux partition starting at sector 2048
printf 'label: dos\nstart=%d, size=+, type=83\n' "$PARTITION_OFFSET_SECTORS" | "$SFDISK" "$IMG"

# 3. Create ext2 filesystem from source directory into a temp file
TMPFS=$(mktemp)
trap "rm -f $TMPFS" EXIT
genext2fs -b "$PARTITION_SIZE_KB" -d "$SRC" "$TMPFS"

# 4. Copy filesystem into image at partition offset
dd if="$TMPFS" of="$IMG" bs=512 seek="$PARTITION_OFFSET_SECTORS" conv=notrunc 2>/dev/null

echo "Done."
