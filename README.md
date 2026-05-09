# MagicOnLinuX
<img alt="Logo" src="assets/MagicOnLinux-Logo.png" width="80">

An Atari ST/TT High Level Emulator for Linux, SDL2 based, running MagiC OS only.

This is kind of successor of:

* *KAOS 1.2* for Atari,
* *KAOS 1.4.2* for Atari,
* *MagiC* for Atari,
* *MagicMac* for Classic Mac OS (68k and PPC),
* *MagicMac X* for MacOS X on PPC (32-bit application) and
* *AtariX* for macOS up to 10.13 "High Sierra" (32-bit application).

Basically MagicOnLinux is an extended and improved AtariX with removed GUI and replaced host file system; in particular the Carbon based MacXFS was replaced with a Linux/Posix based host XFS. Additionally, due to 64-bit host architectures, any callback from emulated to emulator had to be replaced with a new, different concept.

Additionally to AtariX and its predecessors, MagicOnLinux has limited hardware emulation, mainly for video registers, for higher compatibility, basic sound for key click and bell, and network support.

# How to Build and Install on Linux (64-bit or 32-bit)

- git clone https://gitlab.com/AndreasK/magiclinux
- cd magiclinux

Optionally edit "install-all.sh".
Optionaly edit install-rootfs.sh to change rootfs path or initial Atari language.
Optionally adapt some default values in "CMakeLists.txt", e.g. set CMAKE_BUILD_TYPE to "Debug"

Then:

- ./install-all.sh

This should build the emulator program, install it and also register the respective file types and icons.
Finally the Atari root filesystem (C:) is created, populated and configured for your default language.

To replace your keyboard layout, e.g. German Atari with ISO, run these commands (or similar):

- cp -p ~/Documents/MAGIC_C/EXTRAS/KEYTABS/DE_ISO/KEYTABLS.SYS ~/Documents/MAGIC_C/LANG/DE/GEMSYS/MAGIC/XTENSION/
- cp -p ~/Documents/MAGIC_C/EXTRAS/KEYTABS/DE_ISO/KEYTABLS.SYS ~/Documents/MAGIC_C/GEMSYS/MAGIC/XTENSION/

There are also keyboard layouts for US, SZ and SWG in the EXTRAS directory.

In case of problems you may run the commands, included in the shell script, one-by-one.

Alternative root filesystems can be found here: https://tho-otto.de/snapshots/magicmac/.
Make sure that the MAGICLIN.OS files match!

# How to Build and Install on macOS

- git clone https://gitlab.com/AndreasK/magiclinux
- cd magiclinux

Optionaly edit install-rootfs.sh to change rootfs path or initial Atari language.

- Follow the instructions in MACOS.txt.
- ./install_rootfs.sh

# How To Run

If properly installed, start the program magic-on-linux from command line, from your application manager or via an Atari program or ".st" floppy disk image, with double click or "open with...". Otherwise you can find the executable under build/magic-on-linux.

Try to e.g. add command line parameter "--atari-screen-mode=st-high" for misbehaving programs.

Use parameter "-h" or "--help" for an explanation of the parameters.

Especially helpful: parameter "-e" to open the configuration file in a text editor.

The Atari's language can be changed anytime, via command line (-lang=de) or in the config file. If necessary, some localised files are then copied inside root file system.

Atari RAM size is given in bytes and excludes video memory, which is managed separately.

Source files for the Atari code (MagiC kernel and applications) are also available in their respective repository, see below.

# Uninstall Application

For Linux, run:

- sudo ./uninstall.sh

to unregister the application, its icons and MIME types.
To also remove the configuration file, root filesystem and the application itself:

- rm ~/.config/magic-on-linux.conf
- rm -rf ~/Documents/MAGIC_C
- rm -rf build/*

# Screenshots
<img alt="No" src="assets/Atari-Desktop - 256 colours.png" width="1024">
<img alt="Yes" src="assets/Settings.png" width="640">


# Supported

* Emulates MC68020 processor
* Arbitrary screen sizes and colour depths, switchable via config file, command line or in MagiC.
* Host-accelerated true-colour video driver.
* Copy/paste clipboard text between host and emulated system.
* Mouse wheel support (middle button toggles cursor and scroll modes).
* Atari languages EN, DE and FR (emulator EN only).
* Zoom, helpful for original 640x400 or 640x200 resolution
* Basic, limited hardware emulation for video registers.
* Basic sound (key click and bell).
* Full access to host file system, up to root.
* Mounts Atari volume or floppy disk images and primary partions of MBR partitioned disk images.
* Mount file systems, folder or image, via Drag&Drop, readable or read-only.
* ROM cartridge files.
* Command line option to convert Atari text files to UTF-8 and vice-versa, including line endings between CR/LF and LF.
* Some command line switches are provided to override config file settings.

# MagiC Key Combinations

Many of the key combinations used by MagiC are intercepted by Linux' window manager. However, they can be used in combination with the Cmd key:

* The MagiC task manager is activated via Ctrl-Cmd-Alt-Esc (Cmd is the "Windows" key).
* Alternatively use Ctrl-Alt-^ (the key below Esc) on German keyboards. This is the same as in MagicPC.
* The MagiC application switcher is activated with Ctrl-Cmd-Alt-Tab.
* MagiC warmboot is activated with Ctrl-Cmd-Alt-Del. This is usually handled by AES and initiates a regular shutdown.
* MagiC coldboot is activated with Ctrl-Cmd-Alt-ShiftR-Del. This restarts the emulator.

For other keys, consult the original MagiC 6 documentation, e.g.

* Alt-Num0/../9 enters a decimal character code.
* Ctrl-Alt-'<': unhide all applications
* Ctrl-Alt-',': hide other applications
* Ctrl-Alt-'-': hide current application
* Ctrl-Alt-Clr: tidy-up screen
* ...

# Remarks

* To mount disk image partitions via configuration file, specify the same disk image file multiple times.

# Bugs and Agenda

* 68882 FPU emulation should be added, i.e. the line-F-opcodes should work.
* Musashi emulator sources might be synchronised with latest version (see below).

# Example Command to Create a Volume Image:

* "-S 512" for 512 bytes per sector
* "-s 2" for 2 sectors per cluster
* "-F 32" for FAT32, FAT16 and FAT12
* Specify "-v" for verbose output
* Name written to boot sector is "FAT32_1M"
* Filename is "vol-fat32-1M.img"
* Volume size is 1024 kB (1 MB)

mkfs.vfat -S 512 -s 2 -F 32 -v -n "FAT32_1M" -C vol-fat32-1M.img 1024

# Example Command to Create a 720k Floppy Disk Image

mkfs.msdos -C floppy720k.img 720

# License

The MagicOnLinux emulator is licensed according to GPLv3, see LICENSE file.

# External Licenses

**AtariX application for older macOS, multilingual root FS and sources**
see: https://gitlab.com/AndreasK/AtariX

**My Atari Sources**
see: https://gitlab.com/AndreasK/Atari-Mac-MagiC-Sources

**Foreign Atari Sources**
see: https://github.com/freemint/cops

**Musashi 68k emulator in C**
Copyright 1998-2002 Karl Stenerud
Source: https://github.com/kstenerud/Musashi
License: https://github.com/kstenerud/Musashi/readme.txt

**Atari VDI Drivers**
Copyright: Wilfried und Sven Behne, License: mit freundlicher Genehmigung

**Klick**
https://freesound.org/people/BryanSaraiva/sounds/820351/

**Ding**
https://freesound.org/people/datasoundsample/sounds/638638/

**Atari MIME program icon**
https://www.pngegg.com/en/png-mlumk
