#!/bin/bash
if [ "$#" != "2" ]; then
    echo "Usage: update_rootfs.sh magic_c_directory EN|DE|FR" >&2
    exit 2
fi

if [ -d "$1/GEMSYS" ] && [ -d "$1/LANG" ] && [ -d rootfs ]; then
    cp -rpuvi rootfs/* $1
    $1/LANG/LOCALISE.SH "$2"
else
    echo "Invalid source or destination directory" >&2
    exit 1
fi

