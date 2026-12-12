#!/bin/bash
# prerequisites:
#  git clone https://gitlab.com/AndreasK/magiclinux
#  cd magiclinux

echo "install system libraries for graphics, messages and sound..."
case `uname -s` in
Linux*)
    os=linux
    distribution=`lsb_release -i -s 2>/dev/null | tr '[[:upper:]]' '[[:lower:]]'`
    echo "OS distribution is $distribution"

    case "$distribution" in
    ubuntu | debian)
        release=`lsb_release -r -s 2>/dev/null`
        sudo apt install libsdl2-dev libsdl2-mixer-dev
        if test "$release" == "26.04"; then
            echo "Ubuntu 26.04 misses gxmessage. You might try to install the 24.04 version from:"
            echo "    http://de.archive.ubuntu.com/ubuntu/pool/universe/g/gxmessage/gxmessage_3.4.3-2build2_amd64.deb"
        else
            sudo apt install gxmessage
        fi

        # remove this block after manual adaptation for Ubuntu 22.04
        echo "OS release is $release"
        if test "$release" == "22.04"; then
            echo "Ubuntu 22.04 is outdated and needs some adaptations. See MANUAL.txt. Stopping here."
            exit 1
        fi
        # end of block to remove

        ;;
    opensuse | leap)
        echo sudo zypper install SDL2-devel SDL2_mixer-devel cmake pkgconf-pkg-config
        # TODO: gxmessage not a package in openSUSE, but can be compiled from source
        ;;
    fedora | RedHatEnterprise)
        echo sudo yum install SDL2-devel SDL2_mixer-devel cmake
        # TODO: gxmessage not a package in Fedora, but can be compiled from source
        ;;
    *)
        echo "Don't know how to install packages on $distribution; assuming already installed." >&2
        ;;
    esac
    ;;

Darwin*)
    os=macos
    if test "`which port 2>/dev/null`" != ""; then
        echo sudo port install cmake pkgconfig libsdl2 libsdl2_mixer
    elif test "`which brew 2>/dev/null`" != ""; then
        echo sudo brew install sdl2 sdl2_mixer pkg-config cmake
    else
        echo "Don't know how to install packages on macOS." >&2
        echo "Please install MacPorts or HomeBrew first!" >&2
        exit 1
    fi
    ;;

Haiku*)
    os=haiku
    echo pkgman install cmake libsdl2_devel sdl2_mixer_devel
    # TODO: gxmessage not a package in Haiku, but can be compiled from source
    ;;

MINGW*|MINGW*|MSYS*)
    os=win32
    echo "Windows is currently not supported" >&2
    exit 1
    ;;

CYGWIN*)
    os=cygwin
    echo "Cygwin is currently not supported" >&2
    exit 1
    ;;

*)
    echo "unknown operating system" >&2
    exit 1
    ;;
esac

echo "build emulator executable..."
echo mkdir -p build
echo pushd build >/dev/null
# VARIANTS: cmake -DCMAKE_BUILD_TYPE=Debug -DCMAKE_INSTALL_PREFIX:PATH=/opt ..
echo cmake -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release ..
echo make

echo "register emulator with MIME types and icon..."
echo sudo make install
echo popd

case $os in
linux)
    echo "register MIME type and icon for Atari executables ..."
    echo sudo ./install-program-mime-types.sh
    echo sudo ./install-cartridge-mime-types.sh
    if test "`which hatari 2>/dev/null`" != ""; then
        echo "Hatari is installed. Please read instructions in ./install-image-mime-types.sh!"
    else
        echo "Hatari is not installed; register MIME type and icon for Atari ST disk images ..."
        echo sudo ./install-image-mime-types.sh
    fi
    ;;
esac

echo ./install-rootfs.sh
