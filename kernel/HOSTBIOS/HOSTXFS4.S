/*
**
** Dies ist der Atari-Teil des Host-XFS (Magic-on-Linux) fuer MagiX
** Entwickelt mit PASM.
** Tab-Breite: 5
**
** (C) Andreas Kromke 2000/2025-2026
**
*/

	INCLUDE "ERRNO.INC"
	INCLUDE "MGX_XFS.INC"
	INCLUDE "KERNEL.INC"
	INCLUDE "MACXKER.INC"

	XDEF mxfs_init

	XREF int_malloc,int_mfree,diskchange
	XREF drv2devcode,bios_rawdrvr
	XREF MSysX
	XREF Mac_xfsx					; von MAGXBIOS
	XREF dmdx
	XREF pe_slice
	XREF appl_begcritic,appl_endcritic	; Ñndert d2/a2
	XREF Mappl_IOcomplete			; von AESEVT
	XREF memcpy					; von STD



/*
*
* Dies sind die Funktionsnummern fÅr die
* XFS-Funktion auf der Host-Seite.
*
*/

hostxfs_sync		EQU	0
hostxfs_pterm		EQU	1
hostxfs_drv_open	EQU	2
hostxfs_drv_close	EQU	3
hostxfs_path2DD	EQU	4
hostxfs_sfirst		EQU	5
hostxfs_snext		EQU	6
hostxfs_fopen		EQU  7
hostxfs_fdelete	EQU	8
hostxfs_link		EQU	9
hostxfs_xattr		EQU	10
hostxfs_attrib		EQU	11
hostxfs_fchown		EQU	12
hostxfs_fchmod		EQU	13
hostxfs_dcreate	EQU	14
hostxfs_ddelete	EQU	15
hostxfs_DD2name	EQU	16
hostxfs_dopendir	EQU	17
hostxfs_dreaddir	EQU	18
hostxfs_drewinddir	EQU	19
hostxfs_dclosedir	EQU	20
hostxfs_dpathconf	EQU	21
hostxfs_dfree		EQU	22
hostxfs_wlabel		EQU	23
hostxfs_rlabel		EQU	24
hostxfs_symlink	EQU	25
hostxfs_readlink	EQU	26
hostxfs_dcntl		EQU	27
hostxfs_freeDD		EQU  28


/*
*
* Dies sind die Funktionsnummern fÅr die
* GerÑte-Funktion auf der Host-Seite.
*
*/

hostdev_close		EQU	0
hostdev_read		EQU	1
hostdev_write		EQU	2
hostdev_stat		EQU	3
hostdev_seek		EQU	4
hostdev_datime		EQU	5
hostdev_ioctl		EQU	6
hostdev_getc		EQU	7
hostdev_getline	EQU  8
hostdev_putc		EQU	9


/*
*
* Dies sind die eigentlichen Treiber, die Åber eine
* Assemblerschnittstelle mit dem MagiX-Kernel und
* Åber eine C-Schnittstelle mit dem Host-Teil
* kommunizieren.
*
*/

	OFFSET

dd___:			DS.B 6		; MagiX-DD
dd_dirid: 		DS.L 1		; MacOS-DD: Verzeichnis-INode
dd_vrefnum:		DS.W	1		; MacOS-DD: Volume-Nummer

	OFFSET

fd___:			DS.B 12		; MagiX-FD
fd_refnum:		DS.W 1		; MacIntosh-FD

	TEXT

mxfs:
 DC.B	'MMCX_HFS'			; Name
 DC.L	0					; nÑchstes XFS
 DC.L	0					; Flags
 DC.L	mxfs_init
 DC.L	mxfs_sync
 DC.L	mxfs_pterm
 DC.L	mxfs_garbcoll
 DC.L	mxfs_freeDD
 DC.L	mxfs_drv_open
 DC.L	mxfs_drv_close
 DC.L	mxfs_path2DD
 DC.L	mxfs_sfirst
 DC.L	mxfs_snext
 DC.L	mxfs_fopen
 DC.L	mxfs_fdelete
 DC.L	mxfs_frename
 DC.L	mxfs_xattr
 DC.L	mxfs_attrib
 DC.L	mxfs_chown
 DC.L	mxfs_chmod
 DC.L	mxfs_dcreate
 DC.L	mxfs_ddelete
 DC.L	mxfs_DD2name
 DC.L	mxfs_dopendir
 DC.L	mxfs_dreaddir
 DC.L	mxfs_drewinddir
 DC.L	mxfs_dclosedir
 DC.L	mxfs_dpathconf
 DC.L	mxfs_dfree
 DC.L	mxfs_wlabel
 DC.L	mxfs_rlabel
 DC.L	mxfs_symlink
 DC.L	mxfs_readlink
 DC.L	mxfs_dcntl
mxfs_len:


mdev:
 DC.L	mdev_close
 DC.L	mdev_read
 DC.L	mdev_write
 DC.L	mdev_stat
 DC.L	mdev_seek
 DC.L	mdev_datime
 DC.L	mdev_ioctl
 DC.L	mdev_getc
 DC.L	mdev_getline
 DC.L	mdev_putc



***********************************************
*
* <> mxfs_diskchange( DMD *d )
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_diskchange:
 cmpi.l	#E_CHNG,d0
 bne.b	mxdc_ok
 move.l	(sp)+,a0			; DMD zurÅck
 move.w	d_drive(a0),d0
 jmp 	diskchange
mxdc_ok:
 addq.l	#4,sp			; DMD Åberlesen
 rts


***********************************************
*
* void mxfs_init( void )
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_init:
; Kopie ins RAM
 move.w	#3,-(sp)				; lieber FastRAM
 pea		mxfs_len-mxfs
 move.w	#$44,-(sp)
 trap	#1
 addq.l	#8,sp
 tst.l	d0
 beq 	mxfs_init_err

 move.l	d0,-(sp)				; Adresse

 move.l	d0,a0				; dst
 lea		mxfs(pc),a1			; src
 move.w	#mxfs_len-mxfs,d0
 jsr		memcpy

; Kopie anmelden
;pea 	mxfs(pc)				; Adresse der Kopie liegt schon auf Stack
 clr.l	-(sp)
 move.w	#KER_INSTXFS,-(sp)
 move.w	#$130,-(sp)		; Dcntl
 trap	#1
 lea 	12(sp),sp
mxfs_init_err:
 rts


**********************************************************************
*
* void mxfs_sync( a0 = DMD *d )
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_sync:
 move.l	a0,-(sp)					; DMD merken
 move.w	d_drive(a0),-(sp)			; drive
 move.w	#hostxfs_sync,-(sp)			; Funktionsnummer

 lea		(sp),a1					; a1 = Parameter
 lea		MSysX+MacSysX_xfs,a0		; a0 = &Funktionszeiger
 MACPPCE							; Mac aufrufen

 addq.l	#4,sp
 bra 	mxfs_diskchange


**********************************************************************
*
* void mxfs_pterm( a0 = DMD *d, a1 = PD *pd )
*
* Ein Programm wird gerade terminiert. Das XFS kann alle von diesem
* Programm belegten Ressourcen freigeben.
* Alle Ressourcen, von dem der Kernel weiû (d.h. geîffnete Dateien)
* sind bereits vom Kernel freigegeben worden.
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_pterm:
 move.l	a1,-(sp)
 move.w	#hostxfs_pterm,-(sp)

 lea		(sp),a1					; a1 = Parameter
 lea		MSysX+MacSysX_xfs,a0			; a0 = &Funktionszeiger
 MACPPCE							; Mac aufrufen

 addq.l	#6,sp
 rts


**********************************************************************
*
* long mxfs_garbcoll( a0 = DMD *dir )
*
* Sucht nach einem unbenutzten FD
* RÅckgabe TRUE, wenn mindestens einer gefunden wurde.
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_garbcoll:
 moveq	#0,d0
 rts


**********************************************************************
*
* void mxfs_freeDD( a0 = DD *dir )
*
* Der Kernel hat den ReferenzzÑhler des DD auf 0 dekrementiert.
* Die Struktur kann jetzt freigegeben werden.
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_freeDD:
 move.l	a0,-(sp)				; Zeiger auf DD merken
 move.w	#hostxfs_freeDD,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE
 addq.l	#2,sp
 move.l	(sp)+,a0
 jmp 	int_mfree


**********************************************************************
*
* long mxfs_drv_open( a0 = DMD *dmd )
*
* Initialisiert den DMD.
* d_drive ist schon eingetragen, Rest ist 0.
* Diskwechsel auf der Mac-Seite sind z.Zt. noch nicht mîglich,
* daher wird bereits hier ein E_OK geliefert.
*
* Der Host kriegt den DMD, schon mit eingehÑngtem root-DD
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_drv_open:
 move.l	a0,-(sp)				; DMD merken
 tst.l	d_xfs(a0)				; schon initialisiert?
 bne.b	drvop_tstchg			; ja, nur auf Diskwechsel testen
* Der DMD ist frisch. Wir legen einen DD fÅr die root an
 jsr 	int_malloc			; DD der root allozieren
 move.l	(sp),a0
 move.l	d0,d_root(a0)			; DD der root in den DMD eintragen
drvop_tstchg:
* Wir haben jetzt in jedem Fall einen DD fÅr die root

* Es gibt nur einen Parameter, den DMD, da steht alles drin
 move.w	#hostxfs_drv_open,-(sp)
 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE
 addq.l	#2,sp

 move.l   (sp),a0				; a0 = DMD
 tst.l	d0
 bne		drvop_err

* Es ist kein Fehler aufgetreten

 tst.l	d_xfs(a0) 			; DMD schon initialisiert ?
 bne.b	drvop_end				; ja, nix mehr zu tun

* îffentlichen Teil des DMD initialisieren

 move.w	d_drive(a0),d0
 jsr 	drv2devcode
 move.l	(sp),a0				; a0 = DMD

 move.l	d0,d_devcode(a0)		; raw-device eintragen (fÅr Eject)
 move.l	#bios_rawdrvr,d_driver(a0)
 move.l	#mxfs,d_xfs(a0)
 move.w	#-1,d_biosdev(a0)

* îffentlichen Teil des DD initialisieren

 move.l	d_root(a0),a1			; a1 = DD
 move.l	a0,dd_dmd(a1)
 move.w	#1,dd_refcnt(a1)
 moveq	#0,d0				; kein Fehler

drvop_end:
 addq.l	#4,sp
 rts

* Es ist ein Fehler aufgetreten

drvop_err:
 move.l	(sp),a1				; a1 = DMD
 move.l	d0,-(sp)				; Fehlercode sichern (eigentlich nicht nîtig)
 move.l	d_root(a1),a0			; a0 = DD
 jsr		int_mfree
 move.l	(sp)+,d0				; Fehlercode zurÅck
 move.l	(sp),a0				; a0 = DMD
 clr.l	d_root(a0)			; DD der root wieder austragen
 bra 	mxfs_diskchange		; weitere Fehlerbehandlung


**********************************************************************
*
* long mxfs_drv_close( a0 = DMD *dmd , d0 = int mode)
*
* mode == 0:	Frage, ob schlieûen erlaubt, ggf. schlieûen
*		1:	Schlieûen erzwingen, muû E_OK liefern
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_drv_close:
 move.w	d0,-(sp)				; mode
 move.l	a0,-(sp)				; Zeiger auf DMD merken

 move.w	#hostxfs_drv_close,-(sp)
 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE
 addq.l	#2,sp

 move.l	(sp)+,a1				; a1 = DMD
 addq.l	#2,sp
 tst.l	d0					; Freigabe zugelassen?
 bne.b	drvcl_err				; nein
; root freigeben
 move.l	d_root(a1),a0
 clr.l	d_root(a1)
 jsr		int_mfree				; root freigeben
 moveq	#E_OK,d0
drvcl_err:
 rts


**********************************************************************
*
* DD * mxfs_path2DD( a0 = DD * reldir,
*				 a1 = char *pathname,
*				 d0 = int  mode )
*
* d1 ist der Pfad ohne Laufwerk
* -> d0 = DD *dir	  oder Fehlercode
* -> d1 = char *fname
*
* Wandelt den Pfadnamen, der relativ zu <reldir> gegeben ist, in
* einen DD um.
*
* mode == 0: pathname zeigt auf eine beliebige Datei. Gib den DD
*		   zurÅck, in dem die Datei liegt.
*		   gib in a0 einen Zeiger auf den isolierten Dateinamen
*		   zurÅck.
*		1: pathname ist selbst ein Verzeichnis, gib dessen DD
*		   zurÅck, a0 ist danach undefiniert.
*
* RÅckgabe:
*  d0 = DD des Pfades, ReferenzzÑhler entsprechend erhîht
*  d1 = Rest- Dateiname ohne beginnenden '\'
* oder
*  d0 = ELINK
*  d1 = Restpfad ohne beginnenden '\'
*  a0 = DD des Pfades, in dem der symbolische Link liegt. Dies ist
*	   wichtig bei relativen Pfadangaben im Link.
*  a1 = NULL
*		   Der Pfad stellt den Parent des Wurzelverzeichnisses
*		   dar, der Kernel kann, wenn das Laufwerk U: ist, auf
*		   U:\ zurÅckgehen.
*  a1 = Pfad des symbolischen Links. Der Pfad enthÑlt einen
*		   symbolischen Link, womîglich auf ein
*		   anderes Laufwerk. Der Kernel muû den Restpfad <a0>
*		   relativ zum neuen DD <a0> umwandeln.
*		   a1 zeigt auf ein Wort fÅr die ZeichenkettenlÑnge
*		   (gerade Zahl auf gerader Adresse, inkl. EOS),
*		   danach folgt die Zeichenkette. Der Puffer kann
*		   flÅchtig sein, der Kernel kopiert den Pfad um.
*
*
* z.Zt. werden keine SymLinks unterstÅtzt. Auch der Parent eines
* Wurzelverzeichnisses wird nicht korrekt behandelt.
* Es wÑre sinnvoll, einen öberblick Åber alle angeforderten DDs zu haben, um
* einer bereits referenzierten dirID keinen neuen Deskriptor anfordern
* zu mÅssen, sondern einfach den ReferenzzÑhler zu erhîhen.
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_path2DD:
 clr.l	-(sp)				; 16: out: symlink, if return value is ELINK
 move.w	#-1,-(sp)				; 14: out: destination drive for intra-HostXFS link
 move.w	d0,-(sp)				; 12: mode
 move.l	a1,-(sp)				; 8: in/out: pathname/remaining path
 move.l	a0,-(sp)				; 4: in: reldir
 jsr 	int_malloc			; allocate new DD to be filled out by XFS
 move.l	d0,-(sp)				; 0: DD *

 move.w	#hostxfs_path2DD,-(sp)
 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE
 addq.l	#2,sp
 
 tst.l	d0					; success, symbolic link or error?
 bne		p2d_not0

* Neither error nor inter-xfs symlink. The new DD is valid and describes a directory.

 move.w	14(sp),d1				; intra-xfs symlink detected?
 bge.b	p2d_xlink				; yes

* Neither error nor any symlink. Easiest variant.

 move.l	(sp)+,a0				; a0: new DD
 move.l	(sp)+,a1				; a1: reldir
 move.l	dd_dmd(a1),dd_dmd(a0)	; copy DMD pointer to new DD
p2d_exit:
 addq.w	#1,dd_refcnt(a0)		; really allocate new DD
 move	a0,d0				; return d0: new DD
 move.l	(sp)+,d1				; return d1: remaining path
 addq.l	#8,sp				; ignore other local variables
 rts

* No error, but an intra-xfs symlink. The new DD is valid and describes a directory,
* but on a different virtual drive than reldir.

p2d_xlink:
 move.w	d1,d0				; destination drive, 0..25
 lea		dmdx,a2				; DMD table, four bytes per entry
 add.w	d0,d0
 add.w	d0,d0
 add.w	d0,a2
 move.l	(a2),d0				; get corresponding DMD
 beq.b	p2d_xlink_open			; none yet, destination drive not opened

* No error, but an intra-xfs symlink. The new DD is valid and describes a directory,
* but on a different virtual drive than reldir. This virtual drive has already
* been opened, and d0 is its DMD.

p2d_xlink_end:
 move.l	(sp)+,a0				; a0: new DD
 addq.l	#4,sp				; ignore reldir
 move.l	d0,dd_dmd(a0)			; store destination DMD
 bra.b	p2d_exit
 
* No error, but an intra-xfs symlink. The new DD is valid and describes a directory,
* but on a different virtual drive than reldir. This virtual drive has not been
* opened, yet. a2 points to the DMD table entry.

p2d_xlink_open:
 move.l	a2,-(sp)				; store dmdx entry pointer
 jsr 	int_malloc			; allocate new DMD
 move.l	d0,a0
 move.w	14+4(sp),d_drive(a0)	; initialise with drive only
 move.l	a0,-(sp)				; store new DMD
 bsr		mxfs_drv_open			; open HostXFS drive
 move.l	(sp)+,a1				; a1: new DMD
 move.l	(sp)+,a2				; a2: dmdx entry pointer
 tst.l	d0					; was the drive opened?
 bne		p2d_drv_op_failed		; no

* No error, but an intra-xfs symlink. The new DD is valid and describes a directory,
* but on a different virtual drive than reldir. This virtual drive has just been
* opened, and a1 is the new DMD. a2 points to dmdx entry. Note that DMDs have no refcnt.

 move.l	a1,(a2)				; insert new DMD to table dmdx[]
 move.l	a1,d0				; d0 is the DMD, continue as before
 bra.b	p2d_xlink_end

* The DD is valid, but the destination drive could not be opened.
* We must de-allocate the failed DMD and close the DD (which has refcnt 0).
* a1 is the new, failed, DMD.

p2d_drv_op_failed:
 move.l	d0,-(sp)				; store error code
 move.l	a1,a0
 jsr		int_mfree				; free failed DMD
 move.l	4(sp),a0				; a0: new DD
 bsr		mxfs_freeDD			; free it
 move.l	(sp)+,d0				; return d0: error code
 addq.l	#8,sp				; ignore dd and reldir
 move.l	(sp)+,d1				; return d1: remaining path
 addq.l	#8,sp				; ignore other local variables
 rts

* The DD could not opened and must be de-allocated.
* TODO: ELINK handling!

p2d_not0:
 move.l	(sp)+,a0				; a0: new DD
 move.l	d0,-(sp)				; store error code
 jsr		int_mfree				; de-allocate failed DD

 move.l	(sp)+,d0				; return d0: error code
 move.l	(sp)+,a0				; a0: reldir
 move.l	(sp)+,d1				; return d1: remaining path
 addq.l	#8,sp				; ignore other local variables
 move.l	dd_dmd(a0),-(sp)		; put DMD to stack, for disk change handling
 bra		mxfs_diskchange


**********************************************************************
*
* long mxfs_sfirst(a0 = DD *d, a1 = char *name, d0 = DTA *dta,
*			    d1 = int attrib)
*
* RÅckgabe:	d0 = errcode
*		    oder
*			d0 = ELINK
*			a0 = char *link
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_sfirst:
 move.l	dd_dmd(a0),-(sp)
 move.w	d1,-(sp)				; attr
 move.l	d0,-(sp)				; DTA
 move.l	a1,-(sp)				; name
 pea		dd_dirid(a0)			; dir
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_sfirst,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	18(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_snext(a0 = DTA *dta, a1 = DMD *d)
*
* RÅckgabe:	d0 = errcode
*		    oder
*			d0 = ELINK
*			a0 = char *link
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_snext:
 move.l	a1,-(sp)
 move.l	a0,-(sp)				; DTA
 move.w	d_drive(a1),-(sp)		; drv
 move.w	#hostxfs_snext,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 addq.l	#8,sp
 bra 	mxfs_diskchange


**********************************************************************
*
* d0 = FD * mxfs_fopen(a0 = DD *d, a1 = char *name, d0 = int omode,
*				   d1 = int attrib )
*
* ôffnet und/oder erstellt Dateien, ôffnet den Dateitreiber.
* Der Open- Modus ist vom Kernel bereits in die interne
* MagiX- Spezifikation konvertiert worden.
*
* Eine Wiederholung im Fall E_CHNG wird vom Kernel Åbernommen.
*
* RÅckgabe:
* d0 = ELINK: Datei ist symbolischer Link
*		    a0 ist der Dateiname des symbolischen Links
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_fopen:
 move.l	dd_dmd(a0),-(sp)		; DMD retten
 move.w	d0,-(sp)				; omode retten

 move.w	d1,-(sp)				; attrib
 move.w	d0,-(sp)				; omode
 pea		dd_dirid(a0)			; dirID und vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.l	a1,-(sp)				; name
 move.w	#hostxfs_fopen,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE
 lea 	16(sp),sp

 tst.l	d0					; RÅckgabewert
 bmi.b	fop_err				; ist Fehlercode
 move.w	d0,-(sp)				; RefNum (d.h. Mac-Handle (16 Bit))
 jsr 	int_malloc			; FD allozieren
 move.l	d0,a0
 move.w	(sp)+,fd_refnum(a0) 	; RefNum eintragen
 addq.w	#1,fd_refcnt(a0)
 move.l	#mdev,fd_dev(a0)
 move.l	2(sp),fd_dmd(a0)
 move.w	(sp),fd_mode(a0)
;move.l	a0,d0
fop_err:
 addq.l	#2,sp
 bra 	mxfs_diskchange


*********************************************************************
*
* long mxfs_fdelete(a0 = DD *d, a1 = char *name)
*
* Eine Wiederholung im Fall E_CHNG wird vom Kernel Åbernommen.
*
* RÅckgabe:
* d0 = ELINK: Datei ist symbolischer Link
*		    a0 ist der Dateiname des symbolischen Links
*
* Es dÅrfen keine SubDirs oder Labels gelîscht werden.
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_fdelete:
 move.l	dd_dmd(a0),-(sp)
 move.l	a1,-(sp)				; name
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_fdelete,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	12(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_frename(a0 = DD *altdir, a1 = DD *neudir,
*				d0 = char *altname, d1 = char *neuname, d2 = int flag)
*
* d2 = 1: Flink
* d2 = 0: Frename
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_frename:
 move.l	dd_dmd(a0),-(sp)
 move.l	dd_dmd(a1),a2
 move.w	d_drive(a2),-(sp)		; neu-drv
 move.w	d2,-(sp)				; mode
 pea		dd_dirid(a1)			; neudir & vRefNum
 pea		dd_dirid(a0)			; altdir & vRefNum
 move.l	d1,-(sp)				; neuer Name
 move.l	d0,-(sp)				; alter Name
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; altdrv
 move.w	#hostxfs_link,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	24(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_xattr( a0 = DD *dir, a1 = char *name, d0 = XATTR *xa,
*			    d1 = int mode )
*
* mode == 0:	Folge symbolischen Links  (d.h. gib ELINK zurÅck)
*		1:	Folge nicht  (d.h. erstelle XATTR fÅr den Link)
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_xattr:
 move.l	dd_dmd(a0),-(sp)
 move.w	d1,-(sp)				; mode
 move.l	d0,-(sp)				; xattr
 move.l	a1,-(sp)				; Name
 pea		dd_dirid(a0)			; &dirID und vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_xattr,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	18(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_attrib( a0 = DD *dir, a1 = char *name, d0 = int mode,
*				d1 = int attrib )
*
* RÅckgabe:	>= 0 	Attribut
*			<  0 	Fehler
*
* mode == 0:	Lies Attribut
*		1:	Schreibe Attribut
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_attrib:
 move.l	dd_dmd(a0),-(sp)
 move.w	d1,-(sp)				; attrib
 move.w	d0,-(sp)				; mode
 move.l	a1,-(sp)				; Name
 pea		dd_dirid(a0)			; &(dirID und vRefNum)
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_attrib,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	16(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_chown( a0 = DD *dir, a1 = char *name, d0 = int uid,
*			    d1 = int gid )
*
* RÅckgabe:	== 0 	OK
*			<  0 	Fehler
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_chown:
 move.l	dd_dmd(a0),-(sp)
 move.w	d1,-(sp)				; gid
 move.w	d0,-(sp)				; uid
 move.l	a1,-(sp)				; Name
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_fchown,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	16(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_chmod( a0 = DD *dir, a1 = char *name, d0 = int mode )
*
* RÅckgabe:	== 0 	OK
*			<  0 	Fehler
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_chmod:
 move.l	dd_dmd(a0),-(sp)
 move.w	d0,-(sp)				; mode
 move.l	a1,-(sp)				; Name
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_fchmod,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	14(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_dcreate(a0 = DD *d, a1 = char *name, d0 = int mode )
*
* mode ist Åblicherweise "directory file" mit RWXRwXRwX
*
*
* Hier wird "mode" ignoriert!
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_dcreate:
 move.l	dd_dmd(a0),-(sp)
 move.l	a1,-(sp)				; Name
 pea		dd_dirid(a0)			; dir&vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_dcreate,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	12(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_ddelete( a0 = DD *d )
*
* Der DD darf nicht freigegeben werden (bleibt ge-lock-t!)
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_ddelete:
 move.l	dd_dmd(a0),-(sp)
 pea		dd_dirid(a0)			; dir&vRefNum
 move.l	dd_dmd(a0),a1
 move.w	d_drive(a1),-(sp)		; drv
;move.l	a0,a0
 move.w	#hostxfs_ddelete,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 addq.l	#8,sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long dxfs_DD2name(a0 = DD *d, a1 = char *buf, d0 = int buflen)
*
* Wandelt DD in einen Pfadnamen um
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_DD2name:
 move.l	dd_dmd(a0),-(sp)
 move.w	d0,-(sp)				; buflen
 move.l	a1,-(sp)				; buf
 pea		dd_dirid(a0)			; dir
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_DD2name,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	14(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* FD *mxfs_dopendir( a0 = DD *d, d0 = int tosflag )
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_dopendir:
 move.l	dd_dmd(a0),-(sp)
 move.l	a0,-(sp)
 move.w	d0,-(sp)
 jsr 	int_malloc
 move.l	d0,a1				; a1 = DHD *dhd
 move.w	(sp)+,d0				; d0 = int tosflag
 move.l	(sp)+,a0				; a0 = DD *d
 move.l	(sp),dhd_dmd(a1)

 move.l	a1,-(sp)				; DHD
 move.w	d0,-(sp)				; tosflag
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.l	a1,-(sp)				; DHD
 move.w	#hostxfs_dopendir,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	14(sp),sp
 tst.l	d0
 bge.b	dop_ok
; Fehler, DHD wieder freigeben
 move.l	(sp),a0				; DHD
 move.l	d0,(sp)
 jsr 	int_mfree
dop_ok:
 move.l	(sp)+,d0				; DHD * bzw. Fehlercode
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_dreaddir( a0 = void *dh, d0 = int len, a1 = char *buf,
*				  d1 = XATTR *xattr, d2 = long *xr )
*
* För Dreaddir (xattr = NULL) und Dxreaddir
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_dreaddir:
 move.l	dd_dmd(a0),-(sp)
 move.l	d2,-(sp)				; xr
 move.l	d1,-(sp)				; xattr
 move.l	a1,-(sp)				; buf
 move.w	d0,-(sp)				; len
 move.l	dhd_dmd(a0),a1
 move.w	d_drive(a1),-(sp)		; drv
 move.l	a0,-(sp)				; dh
 move.w	#hostxfs_dreaddir,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	22(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_drewinddir( a0 = FD *d )
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_drewinddir:
 move.l	dd_dmd(a0),-(sp)
 move.l	dhd_dmd(a0),a1
 move.w	d_drive(a1),-(sp)		; drv
 move.l	a0,-(sp)				; dh
 move.w	#hostxfs_drewinddir,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 addq.l	#8,sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_dclosedir( a0 = FD *d )
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_dclosedir:
 move.l	dd_dmd(a0),-(sp)
 move.l	dhd_dmd(a0),a1
 move.w	d_drive(a1),-(sp)		; drv
 move.l	a0,-(sp)				; dh
 move.w	#hostxfs_dclosedir,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 addq.l	#2,sp
 move.l	(sp)+,a0
 move.l	d0,-(sp)
 jsr 	int_mfree 			; FD freigeben
 move.l	(sp)+,d0
 addq.l	#2,sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_dpathconf( a0 = DD *d, d0 = int which )
*
* mode = -1:	max. legal value for n in Dpathconf(n)
*		0:	internal limit on the number of open files
*		1:	max. number of links to a file
*		2:	max. length of a full path name
*		3:	max. length of an individual file name
*		4:	number of bytes that can be written atomically
*		5:	information about file name truncation
*			0 = File names are never truncated; if the file name in
*			    any system call affecting  this  directory  exceeds
*			    the  maximum  length (returned by mode 3), then the
*			    error value ERANGE is  returned  from  that  system
*			    call.
*
*			1 = File names are automatically truncated to the maxi-
*			    mum length.
*
*			2 = File names are truncated according	to  DOS  rules,
*			    i.e. to a maximum 8 character base name and a maxi-
*			    mum 3 character extension.
*		6:	0 = case-sensitiv
*			1 = nicht case-sensitiv, immer in Groûschrift
*			2 = nicht case-sensitiv, aber unbeeinfluût
*
*	  If  any  of these items are unlimited, then 0x7fffffffL is
*	  returned.
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_dpathconf:
 move.l	dd_dmd(a0),-(sp)
 move.w	d0,-(sp)				; which
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_dpathconf,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 adda.w	#10,sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_dfree( a0 = DD_FD *dir, a1 = long buf[4] )
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_dfree:
 move.l	dd_dmd(a0),-(sp)
 move.l	a1,-(sp)				; data
 move.l	a0,-(sp)				; DD *
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_dfree,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	12(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_wlabel( a0 = DD *d, a1 = char *name )
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_wlabel:
 move.l	dd_dmd(a0),-(sp)
 move.l	a1,-(sp)				; name
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		  ; drv
 move.w	#hostxfs_wlabel,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 adda.w	#12,sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_rlabel( a0 = DD *d, a1 = char *name,
*				d0 = char *buf, d1 = int len )
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_rlabel:
 move.l	dd_dmd(a0),-(sp)
 move.w	d1,-(sp)				; len
 move.l	d0,-(sp)				; buf
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		  ; drv
 move.w	#hostxfs_rlabel,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	14(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_symlink( a0 = DD *d, a1 = char *name, d0 = char *to )
*
* erstelle symbolischen Link
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_symlink:
 move.l	dd_dmd(a0),-(sp)
 move.l	d0,-(sp)				; to
 move.l	a1,-(sp)				; name
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_symlink,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	16(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_readlink( a0 = DD *d, a1 = char *name, d0 = char *buf,
*				  d1 = int buflen )
*
* Lies symbolischen Link
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_readlink:
 move.l	dd_dmd(a0),-(sp)
 move.w	d1,-(sp)				; buflen
 move.l	d0,-(sp)				; buf
 move.l	a1,-(sp)				; name
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_readlink,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	18(sp),sp
 bra 	mxfs_diskchange


**********************************************************************
*
* long mxfs_dcntl( a0 = DD *d, a1 = char *name, d0 = int cmd,
*			    d1 = long arg )
*
* FÅhrt Spezialfunktionen aus
*
* Darf a0-a2/d0-d2 Ñndern
*

mxfs_dcntl:
 move.l	dd_dmd(a0),-(sp)
 move.l	d1,-(sp)				; arg
 move.w	d0,-(sp)				; cmd
 move.l	a1,-(sp)				; name
 pea		dd_dirid(a0)			; dir & vRefNum
 move.l	dd_dmd(a0),a0
 move.w	d_drive(a0),-(sp)		; drv
 move.w	#hostxfs_dcntl,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs,a0
 MACPPCE

 lea 	18(sp),sp
 bra 	mxfs_diskchange



**********************************************************************
**********************************************************************
*
* Dateitreiber
*
**********************************************************************
**********************************************************************
*
* long mdev_read(a0 = FD *file, d0 = long count, a1 = char *buffer)
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_read:
 move.l	a1,-(sp)				; buffer
 move.l	d0,-(sp)				; count
 move.l	a0,-(sp)				; FD
 move.w	#hostdev_read,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 lea 	14(sp),sp
 rts


**********************************************************************
*
* long mdev_write(a0 = FD *file, d0 = long count, a1 = char *buffer)
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_write:
 move.l	a1,-(sp)				; buffer
 move.l	d0,-(sp)				; count
 move.l	a0,-(sp)				; FD
 move.w	#hostdev_write,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 lea 	14(sp),sp
 rts


**********************************************************************
*
* long mdev_getc( a0 = FD *f, d0 = int mode )
*
* mode & 0x0001:	cooked
* mode & 0x0002:	echo mode
*
* RÅckgabe: ist i.a. ein Langwort bei CON, sonst ein Byte
*		  0x0000FF1A bei EOF
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_getc:
 move.w	d0,-(sp)				; mode
 move.l	a0,-(sp)				; FD
 move.w	#hostdev_getc,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 addq.l	#8,sp
 rts


**********************************************************************
*
* long mdev_getline( a0 = FD *f, a1 = char *buf, d1 = long size,
*				   d0 = int mode )
*
* mode & 0x0001:	cooked
* mode & 0x0002:	echo mode
*
* RÅckgabe: Anzahl gelesener Bytes oder Fehlercode
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_getline:
 move.w	d0,-(sp)				; mode
 move.l	d1,-(sp)				; size
 move.l	a1,-(sp)				; buf
 move.l	a0,-(sp)				; FD
 move.w	#hostdev_getline,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 lea 	16(sp),sp
 rts


**********************************************************************
*
* long mdev_putc( a0 = FD *f, d0 = int mode, d1 = long value )
*
* mode & 0x0001:	cooked
*
* RÅckgabe: Anzahl geschriebener Bytes, 4 bei einem Terminal
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_putc:
 move.l	d1,-(sp)				; val
 move.w	d0,-(sp)				; mode
 move.l	a0,-(sp)				; FD
 move.w	#hostdev_putc,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 lea 	12(sp),sp
 rts


**********************************************************************
*
* long mdev_stat(a0 = FD *f, a1 = long *unselect,
*			    d0 = int rwflag, d1 = long apcode)
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_stat:
 move.l	d1,-(sp)				; apcode
 move.w	d0,-(sp)				; rwflag
 move.l	a1,-(sp)				; unsel
 move.l	a0,-(sp)				; FD
 move.w	#hostdev_stat,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 lea 	16(sp),sp
 rts


**********************************************************************
*
* long mdev_seek(a0 = FD *f,	d0 = long where, d1 = int mode)
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_seek:
 move.w	d1,-(sp)				; mode
 move.l	d0,-(sp)				; where
 move.l	a0,-(sp)				; FD
 move.w	#hostdev_seek,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 lea 	12(sp),sp
 rts


**********************************************************************
*
* long mdev_ioctl(a0 = FD *f,  d0 = int cmd, a1 = void *buf)
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_ioctl:
 move.l	a1,-(sp)				; buf
 move.w	d0,-(sp)				; cmd
 move.l	a0,-(sp)				; FD
 move.w	#hostdev_ioctl,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 lea 	12(sp),sp
 rts


**********************************************************************
*
* long long mdev_datime(a0 = FD *file, a1 = int d[2], d0 = int set)
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_datime:
 move.w	d0,-(sp)				; set
 move.l	a1,-(sp)				; d
 move.l	a0,-(sp)				; FD
 move.w	#hostdev_datime,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 lea 	12(sp),sp
 rts


**********************************************************************
*
* long long mdev_close(a0 = FD *file)
*
* schreibt alles zurÅck, ruft den Dateitreiber auf und gibt ggf.
* den FD frei.
*
* Darf a0-a2/d0-d2 Ñndern
*

mdev_close:
 tst.w	fd_refcnt(a0)			; FD freigeben ?
 beq.b	mdclo_free
 move.l	a0,-(sp)

 move.l	a0,-(sp)				; FD
 move.w	#hostdev_close,-(sp)

 lea		(sp),a1
 lea		MSysX+MacSysX_xfs_dev,a0
 MACPPCE

 addq.l	#6,sp

 move.l	(sp)+,a0
 tst.w	fd_refcnt(a0)			; FD freigeben ?
 bne.b	mdclo_ende
mdclo_free:
 move.l	d0,-(sp)
 jsr 	int_mfree
 move.l	(sp)+,d0
mdclo_ende:
 rts

	END
