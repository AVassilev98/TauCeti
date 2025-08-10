#!/bin/bash

CMAKE_SOURCE_DIR=$1
CMAKE_BINARY_DIR=$2
FREE_LOOP=$(losetup --find)

sudo losetup "$FREE_LOOP" rootfs.img
sudo chmod +666 rootfs.img
sudo parted "$FREE_LOOP" mklabel msdos
sudo parted "$FREE_LOOP" mkpart primary ext2 1MiB 100%
sudo partprobe "$FREE_LOOP"
sudo mkfs.ext2 "$FREE_LOOP"p1

mkdir -p "$CMAKE_BINARY_DIR"/mnt
sudo mount "$FREE_LOOP"p1 "$CMAKE_BINARY_DIR"/mnt
sudo cp -r "$CMAKE_SOURCE_DIR"/filesystem/* "$CMAKE_BINARY_DIR"/mnt/
sudo umount "$CMAKE_BINARY_DIR"/mnt
sudo losetup -d "$FREE_LOOP"
