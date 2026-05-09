;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
;******************************************************************************;
;* 																									*;
;* 		"host based" True Colour-Offscreen-Treiber fÅr MagicOnLinux				*;
;* 																									*;
;******************************************************************************;
;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

;Tabulatorgrîûe:	3
;Kommentare:																;ab Spalte 60


;Labels und Konstanten
						;Header'

VERSION				EQU $0413

INCLUDE "..\..\INC\LINEA.I"
INCLUDE "..\..\INC\TOS.I"
INCLUDE "..\..\INC\SEEDFILL.I"

INCLUDE "..\..\INC\NVDI_WK.I"
INCLUDE "..\..\INC\VDI.I"
INCLUDE "..\..\INC\DRIVER.I"

INCLUDE "..\..\..\INC\MACXKER.INC"

PATTERN_LENGTH 	EQU (32*32)					;FÅllmusterlÑnge bei 32 Ebenen
PAL_LENGTH			EQU 1024						;LÑnge der Pseudo-Palette

c_palette			EQU f_saddr+PATTERN_LENGTH ;Startadresse der Pseudo-Palette

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;NVDI-Treiber initialisieren'
						TEXT

start:
header:				bra.s continue 			;DRVR_bra:        FÅr Aufrufe von normalen Treibern
						DC.B	'OFFSCRN',0			;DRVR_magic
						DC.W	VERSION				;DRVR_version:    Versionsnummer im BCD-Format
						DC.W	header_end-header	;DRVR_header_len: LÑnge des Headers
						DC.W	N_OFFSCREEN			;DRVR_type:       hier: Offscreen-Treiber
						DC.L	init					;Adresse der Installationsfkt.
						DC.L	reset					;Adresse der Reinstallationsfkt.
						DC.L	wk_init
						DC.L	wk_reset
						DC.L	get_opnwkinfo
						DC.L	get_extndinfo
						DC.L	get_scrninfo
						DC.L	get_resinfo
						DC.L	0,0,0,0				;reserviert
organisation:		DC.L	16777216				;DRVR_colors:     Farben
						DC.W	32						;DRVR_planes:     Planes
						DC.W	2						;DRVR_format:     Pixelformat
						DC.W	128+1					;DRVR_flags:      Bitverteilung (0x80: little-endian?)
						DC.W	0,0,0					;reserviert
header_end:


continue:			rts

init: 				movem.l	d0-d2/a0-a2,-(sp)
						move.l	a0,nvdi_struct

						bsr		build_color_maps	;Farbcodierungstabellen erstellen
						moveq 	#8,d0 			;8 Bit Rot-Anteil
						moveq 	#8,d1 			;8 Bit GrÅn-Anteil
						moveq 	#8,d2 			;8 Bit Blau-Anteil
						bsr		init_rgb_tabs

						move.l	#'MgMx',-(sp)
						move.w	#4,-(sp)
						move.l	#'AnKr',-(sp)
						move.w	#39,-(sp)
						trap		#14				; XBIOS getcookie
						adda.w	#12,sp
						move.l	d0,a0				; COOKIE *
						move.l	4(a0),a0			; cookie value, MgMxCookieData *
						move.l	mgmx_cookie_sysx(a0),magic_syshdr

init_exit:			movem.l	(sp)+,d0-d2/a0-a2
						move.l	#WK_LENGTH+PATTERN_LENGTH+PAL_LENGTH,d0 ;LÑnge einer Workstation
						rts

reset:				rts

;Ausgaben von v_opnwk()/v_opnvwk()/v_opnbm() zurÅckliefern
;Vorgaben:
;-
;Eingaben:
;a0.l intout
;a1.l ptsout
;a6.l Workstation
;Ausgaben:
;-
get_opnwkinfo:		movem.l	d0/a0-a2,-(sp)
						move.l	res_x(a6),(a0)+ 	;adressierbare Rasterbreite
						clr.w 	(a0)+ 			;genaue Skalierung mîglich !
						move.l	pixel_width(a6),(a0)+ ;Pixelbreite/Pixelhîhe
						moveq 	#39,d0			;40 Elemente kopieren
						movea.l	nvdi_struct(pc),a2
						movea.l	_nvdi_opnwk_work_out(a2),a2
						lea		10(a2),a2		;work_out + 5
work_out_int:		move.w	(a2)+,(a0)+
						dbra		d0,work_out_int

						move.w	#256,26-90(a0)	;work_out[13]: Anzahl der Farbstifte
						move.w	#1,70-90(a0)	;work_out[35]: Farbe ist vorhanden
						clr.w		78-90(a0)		;work_out[39]: mehr als 32767 Farbabstufungen in der Palette

						moveq 	#11,d0
work_out_pts:		move.w	(a2)+,(a1)+
						dbra		d0,work_out_pts
						movem.l	(sp)+,d0/a0-a2
						rts

;Ausgaben von vq_extnd() zurÅckliefern
;Vorgaben:
;-
;Eingaben:
;a0.l intout
;a1.l ptsout
;a6.l Workstation
;Ausgaben:
;-
get_extndinfo:		movem.l	d0/a0-a2,-(sp)
						moveq 	#44,d0			;45 Elemente kopieren
						movea.l	nvdi_struct(pc),a2
						movea.l	_nvdi_extnd_work_out(a2),a2
ext_out_int:		move.w	(a2)+,(a0)+
						dbra		d0,ext_out_int

						clr.w		0-90(a0)				;work_out[0]: kein Bildschirm
						clr.w		2-90(a0)				;work_out[1]: mehr als 32767 Farbabstufungen
						move.w	#32,8-90(a0)		;work_out[4]: Anzahl der Farbebenen
						move.w	#1,10-90(a0)		;work_out[5]: CLUT vorhanden
						move.w	#2200,12-90(a0)	;work_out[6]: Anzahl der Rasteroperationen
						move.w	#1,38-90(a0)		;work_out[19]: Clipping an

						moveq 	#11,d0
ext_out_pts:		move.w	(a2)+,(a1)+
						dbra		d0,ext_out_pts
						lea		clip_xmin(a6),a2
						move.l	(a2)+,0-24(a1) 	;work_out[46/47]: clip_xmin/clip_ymin
						move.l	(a2)+,4-24(a1) 	;work_out[48/49]: clip_xmax/clip_ymax

						movem.l	(sp)+,d0/a0-a2
						rts

;Ausgaben von vq_scrninfo() zurÅckliefern
;Vorgaben:
;
;Eingaben:
;a0.l intout
;a6.l Workstation
;Ausgaben:
;-
get_scrninfo:		movem.l	d0-d1/a0-a1,-(sp)
						lea		scrninfo(pc),a1
						move.w	(a1)+,(a0)+		;[0] Packed Pixel
						move.w	(a1)+,(a0)+ 	;[1] Software-CLUT
						move.w	(a1)+,(a0)+ 	;[2] Anzahl der Ebenen
						move.l	(a1)+,(a0)+		;[3/4] Farbanzahl
						move.w	bitmap_width(a6),(a0)+	;[5] Bytes pro Zeile
						move.l	bitmap_addr(a6),(a0)+	;[6/7] Bildschirmadresse
						addq.l	#6,a1
						move.w	(a1)+,(a0)+ 	;[8]  Bits der Rot-IntensitÑt
						move.w	(a1)+,(a0)+ 	;[9]  Bits der GrÅn-IntensitÑt
						move.w	(a1)+,(a0)+ 	;[10] Bits der Blau-IntensitÑt
						move.w	(a1)+,(a0)+ 	;[11] kein Alpha-Channel
						move.w	(a1)+,(a0)+ 	;[12] kein Genlock
						move.w	(a1)+,(a0)+ 	;[13] keine unbenutzten Bits
						move.w	bitmap_flags(a6),(a0)+	;[14] Bitorganisation
						move.w 	2(a1),(a0)+		;[15] unbenutzt

						moveq		#111,d0
						lea		scrninfo_mot(pc),a1	;Daten fÅrs Motorola-Format
						btst		#7,bitmap_flags+1(a6)
						beq.s		scrninfo_loop
						lea		scrninfo_int(pc),a1	;Daten fÅrs Intel-Format
scrninfo_loop:		move.w	(a1)+,(a0)+
						dbf		d0,scrninfo_loop

						move.w	#143,d0
scrninfo_clr:		clr.w		(a0)+
						dbf		d0,scrninfo_clr

						movem.l	(sp)+,d0-d1/a0-a1
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;Initialisierung'

;Eingaben:
;a0.l Zeiger auf resinfo-Struktur
get_resinfo:		rts

;Tabellen fÅr die Umsetzung von VDI-Index in Farbwert bauen
;Vorgaben:
;kein Register wird verÑndert
;Eingaben:
;-
;Ausgaben:
;-
build_color_maps:	movem.l	d0/a0-a2,-(sp)
						movea.l	nvdi_struct(pc),a2
						movea.l	_nvdi_colmaptab(a2),a2

						movea.l	_color_map_ptr(a2),a0
						lea		color_map(pc),a1
						moveq		#63,d0
copy_map_loop:		move.l	(a0)+,(a1)+
						dbra		d0,copy_map_loop

						movem.l	(sp)+,d0/a0-a2
						rts


;Die Felder rgb_in_tab und rgb_out_tab fÅr vs_color/vq_color initialisieren
;Vorgaben:
;kein Register wird verÑndert
;Eingaben:
;d0.w Bitanzahl fÅr Rot
;d1.w Bitanzahl fÅr GrÅn
;d2.w Bitanzahl fÅr Blau
;Ausgaben:
;-
init_rgb_tabs: 	movem.l	d0-d6/a0-a1,-(sp)

						moveq		#1,d3
						lsl.w		d0,d3
						subq.w	#1,d3
						move.w	d3,d0				;maximale Rot-IntensitÑt der CLUT
						moveq		#1,d3
						lsl.w		d1,d3
						subq.w	#1,d3
						move.w	d3,d1				;maximale GrÅn-IntensitÑt der CLUT
						moveq		#1,d3
						lsl.w		d2,d3
						subq.w	#1,d3
						move.w	d3,d2				;maximale Blau-IntensitÑt der CLUT

						movem.w	d0-d2,-(sp)

						lea		rgb_in_tab(pc),a0

						moveq		#2,d5
init_rgbi_bloop:	moveq 	#0,d3
init_rgbi_loop:	move.w	d3,d4
						mulu		d0,d4			;*hîchste IntensitÑt
						add.l 	#500,d4		;runden
						divu		#1000,d4
						move.b	d4,(a0)+
						addq.w	#1,d3
						cmp.w 	#1000,d3
						ble.s 	init_rgbi_loop

						move.w	d1,d0
						move.w	d2,d1
						addq.l	#1,a0			;Element 1002 Åberspringen (Wortgrenze!)
						dbra		d5,init_rgbi_bloop

						movem.w	(sp)+,d0-d2

						lea		rgb_out_tab(pc),a1

						moveq		#2,d6
init_rgbo_bloop:	moveq 	#0,d3
						move.w	d0,d5			;maximale IntensitÑt der CLUT
						lsr.w		#1,d5
						ext.l		d5				;Rundungswert
init_rgbo_loop:	move.w	d3,d4			;
						mulu		#1000,d4		;
						add.l		d5,d4			;runden
						divu		d0,d4
						move.w	d4,(a1)+
						addq.w	#1,d3
						cmp.w 	d0,d3
						ble.s 	init_rgbo_loop

						move.w	d1,d0			;maximale IntensitÑt der nÑchsten Grundfarbe
						move.w	d2,d1
						dbra		d6,init_rgbo_bloop

						movem.l	(sp)+,d0-d6/a0-a1
						rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;v_countourfill'

;Zeile absuchen, bis sich die Pixelfarbe Ñndert
;Vorgaben:
;Register d0-d4/a3-a4 kînnen verÑndert werden
;Eingaben:
;d0.w x
;d1.w y
;d2.l clip_xmin/clip_xmax
;a0.l Adresse des Worts fÅr die linke Grenze
;a1.l Adresse des Worts fÅr die rechte Grenze
;a5.l Zeiger auf die Seedfill-Struktur
;Ausgaben:
;d0.w RÅckgabewert
scanline:			move.w	d0,d3 			;X-Start merken
						swap		d3
						move.w	d0,d3 			;wird zweimal gebraucht

						tst.w 	bitmap_width(a6) ;Off-Screen-Bitmap?
						beq.s 	scanline_screen
						sub.w		bitmap_off_x(a6),d0	;horizontale Verschiebung des Ursprungs
						sub.w		bitmap_off_y(a6),d1	;vertikale Verschiebung des Ursprungs
						movea.l	bitmap_addr(a6),a3 ;Adresse der Bitmap
						muls		bitmap_width(a6),d1
						bra.s 	scanline_laddr
scanline_screen:	movea.l	v_bas_ad.w,a3	;Adresse des Bildschirms
						muls		BYTES_LIN.w,d1 ;Y1
scanline_laddr:	adda.l	d1,a3
						asl.w		#2,d0
						adda.w	d0,a3 			;Bildschirmanfang+Y-Zeile+ Zeilenoffset
						asr.w		#2,d0
						movea.l	a3,a4 			;Pos. des Start-Words sichern

						move.l	(a3),d4			;Farbe des Startpunkts sichern

; Startwort
						cmp.w 	d2,d3 			;innerhalb der Clippinggrenzen?
						bgt.s 	try_l

						addq.l	#4,a3 			;Startpunkt Åberspringen

r_word:				cmp.l 	(a3)+,d4
						bne.s 	try_l 			;Begrenzung erreicht
						addq.w	#1,d3 			;eine X-Pos. weiter
						cmp.w 	d2,d3
						blt.s 	r_word

etry_l:				move.w	d2,d3 			;X=clip_xmax


try_l:				move.w	d3,(a1)			;rechte Begrenzung
						swap		d2
						swap		d3 				;X-Start holen
						movea.l	a4,a3 			;alte Startadr.

scan_l:				cmp.w 	d2,d3
						ble.s 	fnd_limits
						move.w	d3,d0 			;X-Start


l_word:				cmp.l 	-(a3),d4
						bne.s 	fnd_limits
						subq.w	#1,d3
						cmp.w 	d2,d3 			;noch innerhalb Cliprect ?
						bgt.s 	l_word

e_limits:			move.w	d2,d3 			;X=clip_xmin

fnd_limits: 		move.w	d3,(a0)			;linke Begrenzung

						move.w	(a5),d0

						cmp.l 	v_1e(a5),d4
						beq.s 	lblE0
						eori.w	#1,d0
lblE0:				move.w	bitmap_off_x(a6),d1
						add.w		d1,(a0)			;Verschiebung des Ursprung bei den Ausgabe-
						add.w		d1,(a1)			;x-Koordinaten korrigieren
						rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; '1. Kontrollfunktionen'

;WK-Tabelle intialisieren
;Eingaben
;a6.l Workstation
;Ausgaben
;Die Workstation wird initialisiert
wk_init:				movem.l	d0-d1/a0-a2,-(sp)

						move.w	#31,planes(a6)	;Anzahl der Bildebenen -1
						move.w	#255,colors(a6) ;hîchste Farbnummer

						move.l	#fbox,p_fbox(a6)
						move.l	#fline,p_fline(a6)
						move.l	#hline,p_hline(a6)
						move.l	#vline,p_vline(a6)
						move.l	#line,p_line(a6)

						move.l	#expblt,p_expblt(a6)
						move.l	#bitblt,p_bitblt(a6)
						move.l	#textblt,p_textblt(a6)

						move.l	#scanline,p_scanline(a6)

						move.l	#get_pixel,p_get_pixel(a6)
						move.l	#set_pixel,p_set_pixel(a6)
						move.l	#transform,p_transform(a6)
						move.l	#set_pattern,p_set_pattern(a6)

						move.l	#set_color_rgb,p_set_color_rgb(a6)
						move.l	#get_color_rgb,p_get_color_rgb(a6)
						move.l	#vdi_to_color,p_vdi_to_color(a6)
						move.l	#color_to_vdi,p_color_to_vdi(a6)

						lea		palette_data(pc),a0
						lea		c_palette(a6),a1
						lea		color_map(pc),a2

						move.w	#255,d1
set_palette:		moveq 	#0,d0
						move.b	(a2)+,d0

						add.w 	d0,d0
						add.w 	d0,d0
						btst		#7,bitmap_flags+1(a6)	;Intel-Format?
						beq.s		set_palette_mot			;nein

						move.b	3(a0,d0.w),(a1)+
						move.b	2(a0,d0.w),(a1)+
						move.b	1(a0,d0.w),(a1)+
						move.b	0(a0,d0.w),(a1)+
						bra.s		set_palette_next

set_palette_mot:	move.l	0(a0,d0.w),(a1)+
set_palette_next:	dbra		d1,set_palette

						movem.l	(sp)+,d0-d1/a0-a2
						rts

wk_reset:			rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; '3. Attributfunktionen'

;RGB-Farbwert fÅr einen VDI-Farbindex setzen
;Vorgaben:
;Register d0-d4/a0-a1 kînnen verÑndert werden
;Eingaben:
;d0.w Rot-IntensitÑt von 0 - 1000
;d1.w GrÅn-IntensitÑt von 0 - 1000
;d2.w Blau-IntensitÑt von 0 - 1000
;d3.w VDI-Farbindex
;a6.l Workstation
;Ausgaben:
;-
set_color_rgb:		lea		c_palette(a6),a1
						add.w 	d3,d3
						add.w		d3,d3

						btst		#7,bitmap_flags+1(a6)	;Intel-Format, umgekehrte Bytereihenfolge?
						beq.s		set_col_rgb_mot

						lea		3(a1,d3),a1
						lea		rgb_in_tab(pc),a0
						move.b	0(a0,d0.w),-(a1)
						lea		1002(a0),a0		;GrÅn-Tabelle
						move.b	0(a0,d1.w),-(a1)
						lea		1002(a0),a0		;Blau-Tabelle
						move.b	0(a0,d2.w),-(a1)
						rts

set_col_rgb_mot:	lea		1(a1,d3),a1

						lea		rgb_in_tab(pc),a0
						move.b	0(a0,d0.w),(a1)+
						lea		1002(a0),a0		;GrÅn-Tabelle
						move.b	0(a0,d1.w),(a1)+
						lea		1002(a0),a0		;Blau-Tabelle
						move.b	0(a0,d2.w),(a1)+
						rts

;RGB-Wert fÅr einen VDI-Farbindex erfragen
;Vorgaben:
;Register d0-d2/a0-a1 kînnen verÑndert werden
;Eingaben:
;d0.w VDI-Farbindex
;d1.w 0: erbetene IntensitÑt zurÅckliefern, sonst realisierte IntensitÑt zurÅckliefern
;a6.l Workstation
;Ausgaben:
;d0.w Rot-IntensitÑt in Promille
;d1.w GrÅn-IntensitÑt in Promille
;d2.w Blau-IntensitÑt in Promille
get_color_rgb:		lea		c_palette(a6),a0
						add.w 	d0,d0
						add.w		d0,d0

						btst		#7,bitmap_flags+1(a6)	;Intel-Format, umgekehrte Bytereihenfolge?
						beq.s		get_col_rgb_mot

						lea		3(a0,d0.w),a0
						lea		rgb_out_tab(pc),a1
						moveq		#0,d0
						move.b	-(a0),d0
						add.w		d0,d0
						move.w	0(a1,d0.w),d0	;Rot-IntensitÑt in Promille
						lea		512(a1),a1
						moveq		#0,d1
						move.b	-(a0),d1
						add.w		d1,d1
						move.w	0(a1,d1.w),d1	;GrÅn-IntensitÑt in Promille
						lea		512(a1),a1
						moveq		#0,d2
						move.b	-(a0),d2
						add.w		d2,d2
						move.w	0(a1,d2.w),d2	;Blau-IntensitÑt in Promille
						rts

get_col_rgb_mot:	lea		1(a0,d0.w),a0
						lea		rgb_out_tab(pc),a1
						moveq		#0,d0
						move.b	(a0)+,d0
						add.w		d0,d0
						move.w	0(a1,d0.w),d0	;Rot-IntensitÑt in Promille
						lea		512(a1),a1
						moveq		#0,d1
						move.b	(a0)+,d1
						add.w		d1,d1
						move.w	0(a1,d1.w),d1	;GrÅn-IntensitÑt in Promille
						lea		512(a1),a1
						moveq		#0,d2
						move.b	(a0)+,d2
						add.w		d2,d2
						move.w	0(a1,d2.w),d2	;Blau-IntensitÑt in Promille
						rts

;Muster setzen (16 x 16 Pixel, 32-Bit oder monochrom)
;Vorgaben:
;Register d0/a0-a1 kînnen verÑndert werden
;Eingaben:
;d0.w Wortanzahl (from n_intin)
;a0.l Zeiger auf das FÅllmuster
;a1.l Zeiger auf die Zieladresse
;a6.l Workstation
;Ausgaben:
;d0.w Planeanzahl - 1
set_pattern:		cmp.w 	#16,d0				; monochrome pattern (16 x 16 bit)?
						bne.s 	set_pattern_col	; no, colour pattern
						REPT 8
						move.l	(a0)+,(a1)+			; copy monochrome pattern
						ENDM
						moveq		#0,d0				;FÅllmuster mit nur einer Ebene
						rts

set_pattern_col:	move.w	#255,d0			;PixelzÑhler
						btst		#7,bitmap_flags+1(a6)	;Intel-Format?
						bne.s		set_pattern_swap

set_pattern_loop:	move.l	(a0)+,(a1)+
						dbra		d0,set_pattern_loop

						moveq		#31,d0			;FÅllmuster mit 32 Ebenen
						rts

set_pattern_swap:	move.l	d1,-(sp)

set_pat_swp_loop:	move.w	(a0)+,d1			;xr
						rol.w		#8,d1				;rx
						swap		d1
						move.w	(a0)+,d1			;rxgb
						rol.w		#8,d1				;rxbg
						swap		d1					;bgrx
						move.l	d1,(a1)+
						dbra		d0,set_pat_swp_loop

						move.l	(sp)+,d1
						moveq		#31,d0			;FÅllmuster mit 32 Ebenen
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

;VDI-Farbindex in realen Farbwert umsetzen
;Vorgaben:
;Register d0/a0-a1 kînnen verÑndert werden
;Eingaben:
;d0.w VDI-Farbindex
;a6.l Workstation
;Ausgaben:
;d0.l Farbwert
vdi_to_color:		lea		c_palette(a6),a0
						add.w 	d0,d0
						add.w		d0,d0
						adda.w	d0,a0
						move.l	(a0),d0
						rts


;Farbwert in VDI-Farbindex umsetzen
;Vorgaben:
;Register d0/a0-a1 kînnen verÑndert werden
;Eingaben:
;d0.l Farbwert
;a6.l Workstation
;Ausgaben:
;d0.w VDI-Farbindex
color_to_vdi:		moveq		#-1,d0
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;4. Rasterfunktionen'


; fd_w is ignored, only fd_wdwidth is used
;Raster transformieren
;Vorgaben:
;Register d0-d7/a0-a5 kînnen verÑndert werden
;Eingaben:
;a0.l Zeiger auf den Quell-MFDB
;a1.l Zeiger auf den Ziel-MFDB
;a6.l Workstation
;Ausgaben:
;-
transform:
						move.l	a0,a2
						move.l	magic_syshdr(pc),a0
						move.l	#9,-(sp)						; host VDI function number
						lea		MacSysX_VDI(a0),a0		; host VDI call
						MACPPC
						addq.l	#4,sp
						rts


;Pixel auslesen
;Vorgaben:
;Register d0-d1/a0 kînnen verÑndert werden
;Eingaben:
;d0.w x
;d1.w y
;a6.l Workstation
;Ausgaben:
;d0.l Farbwert
get_pixel:			tst.w		bitmap_width(a6)
						beq.s		get_pixel_screen
						sub.w		bitmap_off_x(a6),d0	;horizontale Verschiebung des Ursprungs
						sub.w		bitmap_off_y(a6),d1	;vertikale Verschiebung des Ursprungs
						movea.l	bitmap_addr(a6),a0
						muls		bitmap_width(a6),d1
						bra.s		get_pixel_line
get_pixel_screen:	movea.l	v_bas_ad.w,a0
						muls		BYTES_LIN.w,d1
get_pixel_line:	add.l		d1,a0
						add.w		d0,d0
						add.w		d0,d0
						adda.w	d0,a0
						move.l	(a0),d0
						rts

;Pixel setzen
;Vorgaben:
;Register d0-d1/a0 kînnen verÑndert werden
;Eingaben:
;d0.w x
;d1.w y
;d2.l Farbwert
;a6.l Workstation
;Ausgaben:
;-
set_pixel:			tst.w		bitmap_width(a6)
						beq.s		set_pixel_screen
						sub.w		bitmap_off_x(a6),d0	;horizontale Verschiebung des Ursprungs
						sub.w		bitmap_off_y(a6),d1	;vertikale Verschiebung des Ursprungs
						movea.l	bitmap_addr(a6),a0
						muls		bitmap_width(a6),d1
						bra.s		set_pixel_line
set_pixel_screen:	movea.l	v_bas_ad.w,a0
						muls		BYTES_LIN.w,d1
set_pixel_line:	add.l		d1,a0
						add.w		d0,d0
						add.w		d0,d0
						add.w		d0,a0
						move.l	d2,(a0)
						rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;horizontale Linie'


;horizontale Linie mit FÅllmuster ohne Clipping zeichnen
;Vorgaben:
;d0-d2/d4-d7/a1 dÅrfen verÑndert werden
;Eingaben:
;d0.w x1
;d1.w y
;d2.w x2
;d7.w Schreibmodus
;a6.l Zeiger auf die Workstation
;Ausgaben:
;-
fline:
						move.l	a0,-(sp)
						move.l	magic_syshdr(pc),a0
						move.l	#7,-(sp)						; host VDI function number
						lea		MacSysX_VDI(a0),a0		; host VDI call
						MACPPC
						addq.l	#4,sp
						move.l	(sp)+,a0
						rts


;horizontale Linie ohne Clipping zeichnen
;Vorgaben:
;d0-d2/d4-d7/a1 dÅrfen verÑndert werden
;Eingaben
;d0.w x1
;d1.w y
;d2.w x2
;d6.w Linienstil (16-bit pattern, highest bit for leftmost pixel)
;d7.w Schreibmodus
;a6.l Zeiger auf die Workstation
;Ausgaben:
;-
hline:
						move.l	a0,-(sp)
						move.l	magic_syshdr(pc),a0
						move.l	#4,-(sp)						; host VDI function number
						lea		MacSysX_VDI(a0),a0		; host VDI call
						MACPPC
						addq.l	#4,sp
						move.l	(sp)+,a0
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;vertikale Linie'


;vertikale Linie zeichnen
;Eingaben
;d0.w x
;d1.w y1
;d3.w y2
;d6.w Linienmuster
;d7.w Grafikmodus
;a6.l Zeiger auf die Workstation
;Ausgaben
;d0-d7/a1 werden zerstîrt
vline:
						move.l	a0,-(sp)
						move.l	magic_syshdr(pc),a0
						move.l	#5,-(sp)						; host VDI function number
						lea		MacSysX_VDI(a0),a0		; host VDI call
						MACPPC
						addq.l	#4,sp
						move.l	(sp)+,a0
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;schrÑge Linie'

;schrÑge Linie zeichnen
;Eingaben
;d0.w x1
;d1.w y1
;d2.w x2
;d3.w y2
;d6.w Linienmuster
;d7.w Grafikmodus
;a6.l Zeiger auf die Workstation
;Ausgaben
;d0-d7/a1 werden zerstîrt
line:
						move.l	a0,-(sp)
						move.l	magic_syshdr(pc),a0
						move.l	#8,-(sp)						; host VDI function number
						lea		MacSysX_VDI(a0),a0		; host VDI call
						MACPPC
						addq.l	#4,sp
						move.l	(sp)+,a0
						rts


;GefÅlltes Rechteck zeichnen
;Vorgaben:
;Register d0-a6 dÅrfen verÑndert werden
;Eingaben:
;d0.w x1
;d1.w y1
;d2.w x2
;d3.w y2
;a6.l Workstation (wr_mode, f_pointer, f_interior, f_color)
;Ausgaben
;-
fbox:
						move.l	magic_syshdr(pc),a0
						move.l	#6,-(sp)						; host VDI function number
						lea		MacSysX_VDI(a0),a0		; host VDI call
						MACPPC
						addq.l	#4,sp
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'Text fÅr 9 und 10 Punkte'

textblt_exit:		rts

;Textausgabe mit Clipping ab Bufferstart
;Eingaben
;d0.w x-Quelle (xs1)
;d1.w y-Quelle (ys1)
;d2.w x-Ziel (xd1)
;d3.w y-Ziel (yd1)
;d4.w Breite -1
;d5.w Hîhe -1
;a0.l Bufferadresse
;a2.w Bytes pro Bufferzeile
;a6.l Workstation
;Ausgaben
;d0-a5 werden zerstîrt
textblt:				movea.l	v_bas_ad.w,a1	;Adresse des Bildschirms
						movea.w	BYTES_LIN.w,a3 ;Bytes pro Zeile
						tst.w 	bitmap_width(a6) ;Off-Screen-Bitmap?
						beq.s 	textblt_color
						sub.w		bitmap_off_x(a6),d2	;horizontale Verschiebung des Ursprungs
						sub.w		bitmap_off_y(a6),d3	;vertikale Verschiebung des Ursprungs
						movea.l	bitmap_addr(a6),a1 ;Adresse der Bitmap
						movea.w	bitmap_width(a6),a3 ;Bytes pro Zeile
textblt_color: 	clr.w 	r_bgcol(a6)
						move.w	t_color(a6),r_fgcol(a6)
						move.w	wr_mode(a6),r_wmode(a6)
						clr.w		r_splanes(a6)							;hier stand vorher move.w #0,r_splanes(a6) => habe ich ersetzt, weil ich unten das bra.s expand_blt eingefÅgt habe
						move.w 	planes(a6),r_dplanes(a6)
						cmpi.w	#REV_TRANS-REPLACE,r_wmode(a6) ;REVERS TRANSPARENT?
						bne.s		expand_blt
						clr.w 	r_fgcol(a6) 	;r_wmode nur wortweise nutzen!
						move.w	t_color(a6),r_bgcol(a6) ;Textfarbe
						bra.s		expand_blt

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;Expand-Blt'

;Expand-Blt, Raster mit einer Ebene auf 8 Ebenen unter Vorgabe von
;Vorder- und Hintergrundfarbe expandieren
;Vorgaben:
;Register d0-d7/a0-a5.l werden verÑndert
;Eingaben:
;d0.w xq
;d1.w yq
;d2.w xz
;d3.w yz
;d4.w dx
;d5.w dy
;a6.l r_wmode, r_fgcol, r_bgcol, r_saddr, r_daddr, r_swidth, r_wwidth, r_dplanes
expblt: 				movea.l	r_saddr(a6),a0
						movea.l	r_daddr(a6),a1
						movea.w	r_swidth(a6),a2
						movea.w	r_dwidth(a6),a3

;Expand-Blt, Raster mit einer Ebene auf 8 Ebenen unter Vorgabe von
;Vorder- und Hintergrundfarbe expandieren
;Vorgaben:
;Register d0-d7/a0-a5.l werden verÑndert
;Eingaben:
;d0.w xq
;d1.w yq
;d2.w xz
;d3.w yz
;d4.w dx
;d5.w dy
;a0.l Quellblockadresse
;a1.l Zielblockadresse
;a2.w Breite einer Quellzeile in Bytes
;a3.w Breite einer Zielzeile in Bytes
;a6.l r_wmode, r_fgcol, r_bgcol, r_dplanes
expand_blt:
						move.l	a0,a4						; Quellblockadresse, statt a0
						move.l	magic_syshdr(pc),a0
						move.l	#2,-(sp)						; host VDI function number
						lea		MacSysX_VDI(a0),a0		; host VDI call
						MACPPC
						addq.l	#4,sp
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;Bitblocktransfer'

;Bitblocktransfer ohne Clipping
;Vorgaben:
;Register d0-d7/a0-a6 kînnen verÑndert werden
;Eingaben:
;Vorgaben:
;Register d0-d7/a0-a5 kînnen verÑndert werden
;Eingaben:
;Die Paramter 4(sp) bis 18(sp) sind nur vorhanden, wenn skaliert werden muû
;d0.w qx, linke x-Koordinate des Quellrechtecks
;d1.w qy, obere y-Koordinate des Quellrechtecks
;d2.w zx, linke x-Koordinate des Zielrechtecks
;d3.w zy, obere y-Koordinate des Zielrechtecks
;d4.w qdx, Breite der Quelle - 1
;d5.w qdy, Hîhe der Quelle -1
;d6.w zdx, Breite des Ziels - 1
;d7.w zdy, Hîhe des Ziels -1
;a6.l Workstation
;4(sp).w qx ohne Clipping
;6(sp).w qy ohne Clipping
;8(sp).w zx ohne Clipping
;10(sp).w zy ohne Clipping
;12(sp).w qdx ohne Clipping
;14(sp).w qdy ohne Clipping
;16(sp).w zdx ohne Clipping
;18(sp).w zdy ohne Clipping
;Ausgaben:
;-
bitblt:
						bclr		#4,r_wmode+1(a6)						;vrt_cpyfm mit Schreibmodus 0-3?
						bne		expblt

						* vro_cpyfm()

						move.l	magic_syshdr(pc),a0
						move.l	#3,-(sp)						; host VDI function number
						lea		MacSysX_VDI(a0),a0		; host VDI call
						MACPPC
						addq.l	#4,sp
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						DATA

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;Daten fÅr vq_scrninfo()'

scrninfo:			DC.W 2						;Packed Pixels
						DC.W 2						;Software-CLUT
						DC.W 32						;32 Ebenen
						DC.L 16777216				;16777216 Farben
						DC.W 0,0,0
						DC.W 8						;8 Bits fÅr die Rot-IntensitÑt
						DC.W 8						;8 Bits fÅr die GrÅn-IntensitÑt
						DC.W 8						;8 Bits fÅr die Blau-IntensitÑt
						DC.W 8						;8 Bit fÅr Alpha-Channel
						DC.W 0						;kein Bit fÅr Genlock
						DC.W 0						;kein unbenutztes Bit
						DC.W	1
						DC.W	0

scrninfo_mot:		DC.W 16,17,18,19,20,21,22,23 ;Bits der Rot-IntensitÑt
						DCB.W 8,-1
						DC.W 8,9,10,11,12,13,14,15 ;Bits der GrÅn-IntensitÑt
						DCB.W 8,-1
						DC.W 0,1,2,3,4,5,6,7 	;Bits der Blau-IntensitÑt
						DCB.W 8,-1
						DC.W	24,25,26,27,28,29,30,31	;Bits fÅr den Alpha-Channel
						DCB.W 8,-1
						DCB.W 16,-1 				;keine Bits fÅr Genlock
						DCB.W 32,-1 				;unbenutzte Bits

scrninfo_int:		DC.W 	8,9,10,11,12,13,14,15 ;Bits der Rot-IntensitÑt
						DCB.W 8,-1
						DC.W 	16,17,18,19,20,21,22,23 ;Bits der GrÅn-IntensitÑt
						DCB.W 8,-1
						DC.W	24,25,26,27,28,29,30,31 	;Bits der Blau-IntensitÑt
						DCB.W 8,-1
						DC.W	0,1,2,3,4,5,6,7	;Bits fÅr den Alpha-Channel
						DCB.W 8,-1
						DCB.W 16,-1 				;keine Bits fÅr Genlock
						DCB.W 32,-1 				;unbenutzte Bits

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;Farbpalette'

palette_data:
DC.l $00ffffff, $00f20000, $0000e600, $00ffff00, $000000f2, $00e63399, $001acbbb, $00d9d9d9
DC.l $00808080, $00800000, $00008000, $00b6a239, $00000080, $00800080, $00008080, $001a1a1a
DC.l $00000033, $00000066, $00000099, $000000cc, $000000ff, $00003300, $00003333, $00003366
DC.l $00003399, $000033cc, $000033ff, $00006600, $00006633, $00006666, $00006699, $000066cc
DC.l $000066ff, $00009900, $00009933, $00009966, $00009999, $000099cc, $000099ff, $0000cc00
DC.l $0000cc33, $0000cc66, $0000cc99, $0000cccc, $0000ccff, $0000ff00, $0000ff33, $0000ff66
DC.l $0000ff99, $0000ffcc, $0000ffff, $00330000, $00330033, $00330066, $00330099, $003300cc
DC.l $003300ff, $00333300, $00333333, $00333366, $000000c0, $003333cc, $003333ff, $00336600
DC.l $00336633, $00336666, $00336699, $003366cc, $003366ff, $00339900, $00339933, $00339966
DC.l $00339999, $003399cc, $003399ff, $0033cc00, $0033cc33, $0033cc66, $0033cc99, $0033cccc
DC.l $0033ccff, $0033ff00, $0033ff33, $0033ff66, $0033ff99, $0033ffcc, $0033ffff, $00660000
DC.l $00660033, $00660066, $00660099, $006600cc, $006600ff, $00663300, $00663333, $00663366
DC.l $00663399, $006633cc, $006633ff, $00666600, $00666633, $00666666, $00666699, $006666cc
DC.l $006666ff, $00669900, $00669933, $00669966, $00669999, $006699cc, $006699ff, $0066cc00
DC.l $0066cc33, $0066cc66, $0066cc99, $0066cccc, $0066ccff, $0066ff00, $0066ff33, $0066ff66
DC.l $0066ff99, $0066ffcc, $0066ffff, $00990000, $00990033, $00990066, $00990099, $009900cc
DC.l $009900ff, $00993300, $00993333, $00993366, $00993399, $009933cc, $009933ff, $00996600
DC.l $00996633, $00996666, $00996699, $009966cc, $009966ff, $00999900, $00999933, $00999966
DC.l $00999999, $009999cc, $009999ff, $0099cc00, $0099cc33, $0099cc66, $0099cc99, $0099cccc
DC.l $0099ccff, $0099ff00, $0099ff33, $0099ff66, $0099ff99, $0099ffcc, $0099ffff, $00cc0000
DC.l $00cc0033, $00cc0066, $00cc0099, $00cc00cc, $00cc00ff, $00cc3300, $00cc3333, $00cc3366
DC.l $00cc3399, $00cc33cc, $00cc33ff, $00cc6600, $00cc6633, $00cc6666, $00cc6699, $00cc66cc
DC.l $00cc66ff, $00cc9900, $00cc9933, $00cc9966, $00cc9999, $00cc99cc, $00cc99ff, $00cccc00
DC.l $00cccc33, $00cccc66, $00cccc99, $00cccccc, $00ccccff, $00ccff00, $00ccff33, $00ccff66
DC.l $00ccff99, $00ccffcc, $00ccffff, $00ff0000, $00ff0033, $00ff0066, $00ff0099, $00ff00cc
DC.l $00ff00ff, $00ff3300, $00ff3333, $00ff3366, $00ff3399, $00ff33cc, $00ff33ff, $00ff6600
DC.l $00ff6633, $00ff6666, $00ff6699, $00ff66cc, $00ff66ff, $00ff9900, $00ff9933, $00ff9966
DC.l $00ff9999, $00ff99cc, $00ff99ff, $00ffcc00, $00ffcc33, $00ffcc66, $00ffcc99, $00ffcccc
DC.l $00ffccff, $00ffff00, $00ffff33, $00ffff66, $00ffff99, $00ffffcc, $00f20000, $00e60000
DC.l $00c00000, $00b30000, $00800000, $004d0000, $001a0000, $0000f200, $0000e600, $0000c000
DC.l $0000b300, $00008000, $00004d00, $00001a00, $0000001a, $0000004d, $00000080, $000000b3
DC.l $00333399, $000000e6, $00f2f2f2, $00e6e6e6, $00c0c0c0, $00b3b3b3, $004d4d4d, $00000000

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;Laufzeitdaten'

						BSS

nvdi_struct:		DS.L 1						;Zeiger auf nvdi_struct oder 0
magic_syshdr:		DS.L 1

;Farbumwandlungstabelle fÅr 256 Farben
color_map:			DS.B 256

rgb_in_tab: 		DS.B 3006					;UBYTE	rgb_in_tab[3][1002];
rgb_out_tab:		DS.W 768						;UWORD	rgb_out_tab[3][256];

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

						END
