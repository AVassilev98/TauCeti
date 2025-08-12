#!/bin/bash
set -euo pipefail

# Usage: ./mkfs_mac.sh <CMAKE_SOURCE_DIR> <CMAKE_BINARY_DIR> [SIZE_MB]
CMAKE_SOURCE_DIR=${1:?need CMAKE_SOURCE_DIR}
CMAKE_BINARY_DIR=${2:?need CMAKE_BINARY_DIR}
SIZE_MB=${3:-64}                 # default 64 MB

IMG="$CMAKE_BINARY_DIR/rootfs.img"
SRC="$CMAKE_SOURCE_DIR/filesystem"

# Tools
if ! command -v genext2fs >/dev/null 2>&1; then
  echo "genext2fs not found. Install with: brew install genext2fs"
  exit 1
fi

# Compute blocks for ext2 (default block size = 1024 bytes)
BLOCK_SIZE=1024
BLOCKS=$(( SIZE_MB * 1024 * 1024 / BLOCK_SIZE ))

mkdir -p "$CMAKE_BINARY_DIR"

echo "Creating ${SIZE_MB}MB ext2 image at: $IMG"
echo "Source directory: $SRC"
genext2fs -d "$SRC" -B "$BLOCK_SIZE" -b "$BLOCKS" "$IMG"

echo "Done."
