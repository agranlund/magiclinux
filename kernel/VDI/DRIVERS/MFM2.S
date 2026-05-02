; tab size = 3
;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;; ;;;;;;;;
;******************************************************************************;
;* 																									*;
;* 		1-Bit-Bildschirmtreiber fÅr den Mac (monochrom)								*;
;* 																									*;
;******************************************************************************;
;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
;Labels und Konstanten
						; 'Header'

VERSION				EQU $315

.INCLUDE "..\INC\LINEA.I"
.INCLUDE "..\INC\TOS.I"

.INCLUDE "..\INC\NVDI_WK.I"
.INCLUDE "..\INC\VDI.I"
.INCLUDE "..\INC\DRIVER.I"
.INCLUDE "..\INC\PIXMAP.I"

PATTERN_LENGTH 	EQU (32*1)					;FÅllmusterlÑnge bei 1 Ebene
SCROLL_LINE 		EQU 320						;LÑnge eines MOVEM-Bereichs

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'NVDI-Treiber initialisieren'
						TEXT

start:
header:				bra.s continue 			;DRVR_bra:        FÅr Aufrufe von normalen Treibern
						DC.B	'NVDIDRV',0			;ID des NVDI-Treibers
						DC.W	VERSION				;Versionsnummer im BCD-Format
						DC.W	header_end-header	;LÑnge des Headers
						DC.W	N_SCREEN				;Bildschirmtreiber
						DC.L	init					;Adresse der Installationsfkt.
						DC.L	reset					;Adresse der Reinstallationsfkt.
						DC.L	wk_init
						DC.L	wk_reset
						DC.L	get_opnwkinfo
						DC.L	get_extndinfo
						DC.L	get_scrninfo
						DC.L	dev_name
						DC.L	0,0,0,0				;reserviert
organisation:		DC.L	2						;Farben
						DC.W	1						;Planes
						DC.W	2						;Pixelformat
						DC.W	1						;Bitverteilung
						DC.W	0,0,0					;reserviert
header_end:

continue:			rts

;Treiber initialisieren
;Vorgaben:
;nur Register d0 wird verÑndert
;Eingaben:
;d1.l pb
;d3.w ID
;a0.l Zeiger auf nvdi_struct
;a1.l Zeiger auf Treiberstruktur DEVICE_DRIVER
;Ausgaben:
;d0.l LÑnge der Workstation oder 0L bei einem Fehler
init: 				movem.l	d0-d2/a0-a2,-(sp)

						move.l	a0,nvdi_struct
						move.l	a1,driver_struct

						movea.l	nvdi_struct,a0
						movea.l	_nvdi_load_NOD_driver(a0),a2
						lea		organisation,a0
						jsr		(a2)				;DRIVER	*load_NOD_driver( ORGANISATION *info );
						movea.l	driver_struct,a1
						move.l	a0,driver_offscreen(a1)	;kein Treiber vorhanden?
						beq.s		init_err

						bsr		save_screen_vecs
						bsr		set_screen_vecs

						; identical for all indirect colour modes: 2,4ip,16,16ip,256
						movem.l	d0-a6,-(sp)
						moveq		#8,d0				;8 Bit Rot-Anteil
						moveq		#8,d1				;8 Bit GrÅn-Anteil
						moveq		#8,d2				;8 Bit Blau-Anteil
						bsr		init_rgb_tabs

						bsr		init_hardware		; for indirect colour modes: 2,4ip,16,16ip,256
						bsr		init_res 		;VDI-Variablen initialisieren
						bsr		init_vt52		;Daten fÅr VT52
						movem.l	(sp)+,d0-a6

init_exit:			movem.l	(sp)+,d0-d2/a0-a2
						move.l	#WK_LENGTH+PATTERN_LENGTH,d0 ;LÑnge einer Workstation
						rts

init_err:			movem.l	(sp)+,d0-d2/a0-a2
						moveq		#0,d0				;Fehler aufgetreten
						rts

;VT52-Emulator an die gewÑhlte Auflîsung anpassen (alle Treiber)
;kein Register wird zerstîrt
init_vt52:			movem.l	d0-d4/a0-a2,-(sp)
						movea.l	nvdi_struct,a0
						movea.l	_nvdi_sys_font_info(a0),a0	;Zeiger auf Informationen Åber den Systemfont

						movem.w	x_res,d0-d1 	;xres,yres
						addq.w	#1,d0
						addq.w	#1,d1
						move.w	line_width,d2
						move.w	d0,V_REZ_HZ.w	;Sichtbare Breite in Pixeln
						move.w	d1,V_REZ_VT.w	;Sichtbare Hîhe in Zeilen
						movea.l	_sf_font_hdr_ptr(a0),a1	;Zeiger auf die Systemfont-Header
						lea		88(a1),a1		;8*8-Systemzeichensatz
						cmpi.w	#400,d1			;weniger als 400 Zeilen?
						blt.s 	init_vt52_font
						lea		88(a1),a1 		;8*16-Systemzeichensatz
init_vt52_font:	move.l	dat_table(a1),V_FNT_AD.w ;Adresse des Fontimage
						move.l	off_table(a1),V_OFF_AD.w ;Adresse der HOT
						move.w	#256,V_FNT_WD.w ;Breite des Fontimages in Bytes
						move.l	#$ff0000,V_FNT_ND.w ;Nummer des letzten/ersten Zeichens
						move.w	form_height(a1),d3 ;Zeichenhîhe
						move.w	d3,V_CEL_HT.w	;Zeichenhîhe
						lsr.w 	#3,d0
						subq.w	#1,d0 			;Textspaltenanzahl - 1
						divu		d3,d1
						subq.w	#1,d1 			;Textzeilenanzahl - 1
						mulu		d3,d2 			;Bytes pro Textzeile
						movem.w	d0-d2,V_CEL_MX.w ;V_CEL_MX, V_CEL_MY, V_CEL_WR
						move.l	#1,V_COL_BG.w ;Hinter-/Vordergrundfarbe (0x204a)
						move.w	#1,V_HID_CNT.w ;Cursor aus!
						move.w	#256,RESERVED.w ;blinken
						move.w	#$1e1e,V_PERIOD.w ;Blinkrate des Cursors/ZÑhler
						move.l	v_bas_ad.w,V_CUR_AD.w ;Cursoradresse
						clr.l 	V_CUR_XY.w		;Cursor nach links oben
						clr.w 	V_CUR_OF.w		;Offset von v_bas_ad
						; only for drivers with VT52
						move.l	#vtm_con,con_state.w		; standard CON output, no pending Esc sequence
						movem.l	(sp)+,d0-d4/a0-a2
						rts

save_screen_vecs:	movea.l	nvdi_struct,a0
						movea.l	_nvdi_mouse_tab(a0),a1 ;Adresse der Maustabelle
						lea		mouse_tab,a2
						REPT 3
						move.l	(a1)+,(a2)+
						ENDM

						movea.l	_nvdi_bios_tab(a0),a1
						lea		bios_tab,a2
						REPT 5
						move.l	(a1)+,(a2)+
						ENDM
						rts

set_screen_vecs:	movea.l	nvdi_struct,a0
						movea.l	_nvdi_mouse_tab(a0),a1 ;Adresse der Maustabelle
						move.l	#mouse_len,_mouse_buffer(a1) ;Adresse des Redraw-Buffers
						move.l	#draw_sprite,_draw_spr_vec(a1) ;Routine zum Sprite-Zeichnen
						move.l	#undraw_sprite,_undraw_spr_vec(a1) ;Routine zum Sprite-Redraw

						movea.l	_nvdi_bios_tab(a0),a1
						move.l	#V_HID_CNT.w,_cursor_cnt_vec(a1)	;Zeiger auf den Hide-Counter
						move.l	#vbl_cursor,_cursor_vbl_vec(a1)	;Zeiger auf Cursor-Routine im VBL
						move.l	#con_state,_vt52_vec_vec(a1)		;VT52-Vektor eintragen
						move.l	#vtm_con,_con_vec(a1)					;Routine fÅr CON-Ausgaben
						move.l	#vtm_rawcon,_rawcon_vec(a1)			;Routine fÅr RAW-Ausgaben
						rts

reset_screen_vecs:
						movea.l	nvdi_struct,a0
						movea.l	_nvdi_mouse_tab(a0),a1 ;Adresse der Maustabelle
						lea		mouse_tab,a2
						REPT 3
						move.l	(a2)+,(a1)+
						ENDM

						movea.l	_nvdi_bios_tab(a0),a1	; 5 Zeiger des MVDI-Kernels, siehe DRIVER.I
						lea		bios_tab,a2
						REPT 5
						move.l	(a2)+,(a1)+
						ENDM
						rts

;Treiber entfernen
;Vorgaben:
;kein Register wird verÑndert
;Eingaben:
;a0.l Zeiger auf nvdi_struct
;a1.l Zeiger auf Treiberstruktur DEVICE_DRIVER
;Ausgaben:
;-
reset:				movem.l	d0-d2/a0-a2,-(sp)
						movea.l	_nvdi_unload_NOD_driver(a0),a2
						movea.l	driver_offscreen(a1),a0	;Offscreen-Treiber entfernen
						jsr		(a2)				;WORD	unload_NOD_driver( DRIVER *drv );
						bsr		reset_screen_vecs
						movem.l	(sp)+,d0-d2/a0-a2
						rts

;Ausgaben von v_opnwk()/v_opnvwk()/v_opnbm() zurÅckliefern
;Vorgaben:
;-
;Eingaben:
;d1.l pb oder 0L
;a0.l intout
;a1.l ptsout
;a6.l Workstation
;Ausgaben:
;-
get_opnwkinfo:		movem.l	d0/a0-a2,-(sp)
						move.w	x_res,(a0)+ 	;[0]: adressierbare Rasterbreite
						move.w	y_res,(a0)+ 	;[1]: adressierbare Rasterhîhe
						clr.w 	(a0)+ 			;[2]: genaue Skalierung mîglich!
						move.l	pixw,(a0)+		;[3] und [4]: Pixelbreite/Pixelhîhe in Êm
						moveq 	#39,d0			;40 Elemente kopieren
						movea.l	nvdi_struct(pc),a2
						movea.l	_nvdi_opnwk_work_out(a2),a2
						lea		10(a2),a2		;work_out + 5
work_out_int:		move.w	(a2)+,(a0)+
						dbra		d0,work_out_int

						move.w	#2,26-90(a0)	;work_out[13]: Anzahl der Farben
						move.w	#1,70-90(a0)	;work_out[35]: Farbe ist vorhanden
						move.w	#0,78-90(a0)	;work_out[39]: mehr als 32767 Farbabstufungen in der Palette

						moveq 	#11,d0
work_out_pts:		move.w	(a2)+,(a1)+
						dbra		d0,work_out_pts
						movem.l	(sp)+,d0/a0-a2
						rts

;Ausgaben von vq_extnd() zurÅckliefern
;Vorgaben:
;-
;Eingaben:
;d1.l pb oder 0L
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

						move.w	#0,2-90(a0)			;work_out[1]: mehr als 32767 Farbabstufungen
						move.w	#1,8-90(a0)			;work_out[4]: Anzahl der Farbebenen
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
;d1.l pb oder 0L
;a0.l intout
;a6.l Workstation
;Ausgaben:
;-
get_scrninfo:		movem.l	d0-d1/a0-a1,-(sp)
						moveq 	#8,d0 			;8 Bits pro FarbintensitÑt

scrninfo_clut:		move.w	#2,(a0)+ 		;[0] Packed Pixel
						move.w	#1,(a0)+ 		;[1] Hardware-CLUT
						move.w	#1,(a0)+ 		;[2] Anzahl der Ebenen
						move.l	#2,(a0)+			;[3/4] Farbanzahl
						move.w	BYTES_LIN.w,(a0)+	;[5] Bytes pro Zeile
						move.l	v_bas_ad.w,(a0)+	;[6/7] Bildschirmadresse
						move.w	d0,(a0)+ 		;[8]  Bits der Rot-IntensitÑt
						move.w	d0,(a0)+ 		;[9]  Bits der GrÅn-IntensitÑt
						move.w	d0,(a0)+ 		;[10] Bits der Blau-IntensitÑt
						move.w	#0,(a0)+ 		;[11] kein Alpha-Channel
						move.w	#0,(a0)+ 		;[12] kein Genlock
						move.w	#0,(a0)+ 		;[13] keine unbenutzten Bits
						move.w	#1,(a0)+			;[14] Bitorganisation
						clr.w 	(a0)+				;[15] unbenutzt

						clr.w		(a0)+
						move.w	#254,d0
						moveq		#1,d1
scrninfo_loop: 	move.w	d1,(a0)+
						dbra		d0,scrninfo_loop

						movem.l	(sp)+,d0-d1/a0-a1
						rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'Initialisierung'

;AuflîsungsabhÑngige Daten initialisieren
;Eingaben
;xres, yres, line_width, pixw, pixh, fonts
;Ausgaben
;kein Register wird zerstîrt
init_res:			movem.l	d0-d2/a0,-(sp)
						movea.l	nvdi_struct(pc),a0
						movea.l	_nvdi_vdi_setup_ptr(a0),a0

						move.l	PM_baseAddr(a0),vram
						move.w	PM_rowBytes(a0),d0
						and.w		#$1fff,d0
						move.w	d0,line_width
						move.w	PM_bounds+R_right(a0),d0
						sub.w		PM_bounds+R_left(a0),d0
						subq.w	#1,d0
						move.w	d0,x_res
						move.w	PM_bounds+R_bottom(a0),d0
						sub.w		PM_bounds+R_top(a0),d0
						subq.w	#1,d0
						move.w	d0,y_res

						; Bei 2 Farben wird ein "normal" groûer Pixel angenommen
						move.w	#278,pixw		; Pixel-Breite in Êm
						move.w	#278,pixh		; Pixel-Hîhe in Êm

						move.l	vram,v_bas_ad.w ;Bildadresse
						move.w	#1,PLANES.w 	;Anzahl der Bildebenen
						move.w	line_width,d2	;Bytes pro Zeile
						move.w	d2,WIDTH.w		;Bytes pro Zeile
						move.w	d2,BYTES_LIN.w ;Bytes pro Zeile

						movem.l	(sp)+,d0-d2/a0
						rts

;Die Felder rgb_in_tab und rgb_out_tab fÅr vs_color/vq_color initialisieren
; Nur fÅr "indirect colour"-Modi: 2,4ip,16,16ip und 256 (identische Funktion)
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

						lea		rgb_in_tab,a0

init_rgbi_bloop:	moveq 	#0,d3
init_rgbi_loop:	move.w	d3,d4
						mulu		d0,d4			;*hîchste IntensitÑt
						add.l 	#500,d4		;runden
						divu		#1000,d4
						move.b	d4,(a0)+
						addq.w	#1,d3
						cmp.w 	#1000,d3
						ble.s 	init_rgbi_loop

						movem.w	(sp)+,d0-d2

						lea		rgb_out_tab,a1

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

						movem.l	(sp)+,d0-d6/a0-a1
						rts

	; VT52
	INCLUDE "MFM2VT.S"

	; Sprite (mouse pointer)
	INCLUDE "MFM2SP.S"


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'Setmode'

palette_data:		DC.W $0fff,$00

; Nur fÅr "indirect colour"-Modi: 2,4ip,16,16ip und 256
init_hardware:
set_dflt_palette: movem.l	d0-d3/a0-a2/a6,-(sp)

						lea		palette_data(pc),a0 ;Zeiger auf Palettendaten
						moveq 	#0,d3 			;Farbindex

set_palette:		move.w	d3,d0
						add.w 	d0,d0
						move.w	0(a0,d0.w),d4	;FarbintensitÑt im TT-Format
						ror.w 	#8,d4

						moveq 	#15,d0
						moveq 	#15,d1
						moveq 	#15,d2
						and.w 	d4,d0 			;IntensitÑt von 0-15
						mulu		#1000,d0
						divu		d1,d0				;IntensitÑt in Promille (0-1000)
						rol.w 	#4,d4
						and.w 	d4,d1 			;IntensitÑt von 0-15
						mulu		#1000,d1
						divu		d2,d1				;IntensitÑt in Promille (0-1000)
						rol.w 	#4,d4
						and.w 	d4,d2				;IntensitÑt von 0-15
						mulu		#1000,d2
						divu		#15,d2			;IntensitÑt in Promille (0-1000)

						movem.l	d3/a0/a2,-(sp)
						bsr		set_color_rgb
						movem.l	(sp)+,d3/a0/a2

						addq.w	#1,d3 			;Farbnummer erhîhen
						cmp.w 	#2,d3 			;schon alle Farben gesetzt?
						blt.s 	set_palette
						movem.l	(sp)+,d0-d3/a0-a2/a6
						rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; '1. Kontrollfunktionen'

;Workstation intialisieren
;Vorgaben:
;kein Register darf verÑndert werden
;Eingaben:
;d1.l pb oder 0L
;a6.l Workstation
;Ausgaben:
;-
wk_init:
						move.l	x_res,res_x(a6) ;Auflîsung
						move.w	#0,planes(a6)	;Anzahl der Bildebenen -1
						move.w	#1,colors(a6) ;hîchste Farbnummer
						clr.w 	res_ratio(a6)	;SeitenverhÑltnis
						move.l	res_x(a6),clip_xmax(a6) ;clip_xmax/clip_ymax

						; only for drivers with VT52: all non-ST modes and monochrome
						move.l	p_escapes(a6),escape_ptr
						move.l	#v_escape,p_escapes(a6)

						; only for indirect colour modes: 2,4ip,16,16ip und 256
						move.l	#set_color_rgb,p_set_color_rgb(a6)
						move.l	#get_color_rgb,p_get_color_rgb(a6)

						rts

;Workstation entfernen
;Vorgaben:
;kein Register darf verÑndert werden
;Eingaben:
;a6.l Workstation
;Ausgaben:
;-
wk_reset:			rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; '3. Attributfunktionen' (identisch fÅr Modi: 2,4ip,16,16ip und 256)

;RGB-Farbwert fÅr einen VDI-Farbindex setzen
; Nur fÅr "indirect colour"-Modi: 2,4ip,16,16ip und 256 (identische Funktion)
;Vorgaben:
;Register d0-d4/a0-a1 kînnen verÑndert werden
;Eingaben:
;d0.w Rot-IntensitÑt von 0 - 1000
;d1.w GrÅn-IntensitÑt von 0 - 1000
;d2.w Blau-IntensitÑt von 0 - 1000
;d3.w VDI-Farbindex
;Ausgaben:
;-
set_color_rgb:		lea		vdi_palette(pc),a1 ;VDI-Palette
						move.w	d3,d4
						add.w 	d4,d4
						add.w 	d3,d4
						add.w 	d4,d4 			;*6 fÅr Tabellenzugriff
						adda.w	d4,a1
						move.w	d0,(a1)+			;Rot in VDI-Palette eintragen
						move.w	d1,(a1)+			;GrÅn in die VDI-Palette eintragen
						move.w	d2,(a1)+			;Blau in die VDI-Palette eintragen

						move.l	a2,-(sp)
						clr.l 	-(sp)
						movea.l	sp,a0
						addq.l	#1,a0

						lea		rgb_in_tab,a1	;Tabelle ohne Kalibrierung

						move.b	(a1,d0.w),(a0)+	;IntensitÑt der Grundfarbe setzen
						move.b	(a1,d1.w),(a0)+	;IntensitÑt der Grundfarbe setzen
						move.b	(a1,d2.w),(a0)+	;IntensitÑt der Grundfarbe setzen

						move.l	sp,-(sp) 		;Zeiger auf XRGB-Buffer
						move.w	#1,-(sp) 		;nur einen Paletteneintrag setzen
						move.w	d3,-(sp) 		;Farbnummer
						move.w	#VSETRGB,-(sp)
						trap		#XBIOS
						lea		14(sp),sp		;Stack korrigieren
						movea.l	(sp)+,a2
						rts

;RGB-Farbwert fÅr einen VDI-Farbindex zurÅckliefern
; Nur fÅr "indirect colour"-Modi: 2,4ip,16,16ip und 256 (identische Funktion)
;Vorgaben:
;Register d0-d2/a0-a1 kînnen verÑndert werden
;Eingaben:
;d0.w VDI-Farbindex
;d1.w 0: erbetene IntensitÑt zurÅckliefern, sonst realisierte IntensitÑt zurÅckliefern
;Ausgaben:
;d0.w Rot-IntensitÑt von 0 - 1000
;d1.w GrÅn-IntensitÑt von 0 - 1000
;d2.w Blau-IntensitÑt von 0 - 1000
get_color_rgb:		add.w 	d0,d0
						move.w	d0,d2
						add.w 	d0,d0
						add.w 	d2,d0				;mit 6 multiplizieren
						lea		vdi_palette(pc),a0
						adda.w	d0,a0
						tst.w 	d1					;tatsÑchliche IntensitÑt?
						bne.s 	get_color_real
						move.w	(a0)+,d0			;Rot
						move.w	(a0)+,d1			;GrÅn
						move.w	(a0)+,d2			;Blau
						rts

get_color_real:	move.w	(a0)+,d0			;Rot
						move.w	(a0)+,d1			;GrÅn
						move.w	(a0)+,d2			;Blau

						move.l	a2,-(sp)
						lea		rgb_in_tab,a1
						lea		rgb_out_tab,a2

						move.b	0(a1,d0.w),d0	;IntensitÑt fÅr die CLUT (0-255)
						and.w		#$ff,d0
						add.w		d0,d0
						move.w	0(a2,d0.w),d0	;
						move.b	0(a1,d1.w),d1	;IntensitÑt fÅr die CLUT (0-255)
						and.w		#$ff,d1
						add.w		d1,d1
						move.w	0(a2,d1.w),d1	;
						move.b	0(a1,d2.w),d2	;IntensitÑt fÅr die CLUT (0-255)
						and.w		#$ff,d2
						add.w		d2,d2
						move.w	0(a2,d2.w),d2	;
						movem.l	(sp)+,a2
						rts

dummy:				rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

						DATA

dev_name:			DC.B	'Mac 2 Farben',0
						EVEN

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'Laufzeitdaten'

						BSS

nvdi_struct:		DS.L 1						;Zeiger auf nvdi_struct oder 0
driver_struct:		DS.L 1

x_res:				DS.W 1						;adressierbare Rasterbreite (von 0 aus)
y_res:				DS.W 1						;adressierbare Rasterhîhe (von 0 aus)
pixw: 				DS.W 1						;Pixelbreite in Mikrometern
pixh: 				DS.W 1						;Pixelhîhe in Mikrometern
line_width: 		DS.W 1						;Bytes pro Pixelzeile
vram: 				DS.L 1						;Adresse des Video-RAMs

		; only for drivers with indirect colour (2,4ip,16,16ip,256)
rgb_in_tab: 		DS.B 1002
rgb_out_tab:		DS.W 256
vdi_palette:		DS.W 6						;Palette zum Speichern der VDI-FarbintesitÑten

		; only for drivers with VT52
escape_ptr:			DS.L 1
bios_tab:			DS.L 5						;alte NVDI-Bios-Vektoren

		; only for drivers with draw_sprite
mouse_tab:			DS.L 4						;alte Vektoren in mouse_tab
mouse_len:			DS.W 1
mouse_addr: 		DS.L 1
mouse_stat: 		DS.W 1
mouse_savebuf: 	DS.B 32*1

ds.l 128				; why?

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						END
