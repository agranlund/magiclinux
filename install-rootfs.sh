#!/bin/bash

# If you change the rootfs path, you must later adapt the config file accordingly!
ROOTFS=~/Documents/MAGIC_C
# This is only the default language, it can easily be changed later.
INITIAL_LANGUAGE=EN

# Note that macOS only knows "-v" and "-n" and not "--verbose" and "--update=none".
if [[ "${OSTYPE}" == "linux-gnu"* ]]; then
    OPT_UPDATE_NONE='--update=none'
    OPT_VERBOSE='--verbose'
elif [[ "$OSTYPE" == "darwin"* ]]; then
    OPT_UPDATE_NONE='-n'
    OPT_VERBOSE='-v'
else
    OPT_UPDATE_NONE='-n'
    OPT_VERBOSE='-v'
fi

echo "create Atari root filesystem C: in $ROOTFS  ..."
mkdir -p $ROOTFS
cp -rp $OPT_UPDATE_NONE rootfs/* $ROOTFS/
echo "localise Atari root filesystem to $INITIAL_LANGUAGE ..."
touch $ROOTFS/MAGICLIN.OS
$ROOTFS/LANG/LOCALISE.SH $INITIAL_LANGUAGE
