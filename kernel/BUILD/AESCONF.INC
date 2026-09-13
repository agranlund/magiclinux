**********************************************************************
*
* AES-Konfiguration fÅr MagicOnLinux
*
**********************************************************************

	; Versionsnummern

VER_MAGIC      EQU $0622         ; 16 bit, Version 6.22
VER_MAGIC_DATE EQU $05092026     ; 32 bit: DDMMYYYY
VER_MAGIC_REL  EQU 3             ; 16 bit: 0=‡ 1=· 2=‚ 3=release


	; Konfiguration

MACOS_MENU_SUPPORT  EQU  0       ; veraltet
MANIPULATE_STARTPIC EQU  1       ; lÑût den Hintergrund fÅr CHGRES stehen, ggf. nicht sinnvoll
FASTCLICK_SUPPORT   EQU  1       ; ab MagiC 6.22
MACOS_SUPPORT       EQU  1       ; Integration mit dem Emulator
VT52_TIMEOUT        EQU  3       ; Sekunden, war urprÅnglich 10
WHEEL_SUPPORT       EQU  1       ; Mausrad wird unterstÅtzt
