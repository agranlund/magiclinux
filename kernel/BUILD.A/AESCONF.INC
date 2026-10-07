**********************************************************************
*
* AES-Konfiguration fÅr MagiC (fÅr Atari)
*
**********************************************************************

	; Konfiguration

MACOS_MENU_SUPPORT  EQU  0       ; veraltet
MANIPULATE_STARTPIC EQU  0       ; lÑût den Hintergrund fÅr CHGRES stehen, ggf. nicht sinnvoll
FASTCLICK_SUPPORT   EQU  1       ; ab MagiC 6.22
MACOS_SUPPORT       EQU  0       ; Integration mit dem Emulator
VT52_TIMEOUT        EQU  5       ; Sekunden
WHEEL_SUPPORT       EQU  0       ; Mausrad nur fÅr MagicOnLinux

	; Versionsnummern

	IF FASTCLICK_SUPPORT
VER_MAGIC      EQU $0630         ; 16 bit, Version 6.30
	ELSE
VER_MAGIC      EQU $0621         ; 16 bit, Version 6.21
	ENDIF
VER_MAGIC_DATE EQU $07102026     ; 32 bit: DDMMYYYY
VER_MAGIC_REL  EQU 3             ; 16 bit: 0=‡ 1=· 2=‚ 3=release
