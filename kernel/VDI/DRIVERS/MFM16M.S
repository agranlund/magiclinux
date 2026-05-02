; tab size = 3
;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
;******************************************************************************;
;* 																									*;
;*			32-Bit-Bildschirmtreiber fÅr den Mac (16M Farben, true colour)			*;
;* 																									*;
;******************************************************************************;
;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
;Labels und Konstanten
						; 'Header'

VERSION				EQU $0315

.INCLUDE "..\INC\LINEA.I"
.INCLUDE "..\INC\TOS.I"

.INCLUDE "..\INC\NVDI_WK.I"
.INCLUDE "..\INC\VDI.I"
.INCLUDE "..\INC\DRIVER.I"
.INCLUDE "..\INC\PIXMAP.I"

PATTERN_LENGTH 	EQU (32*32)					;FÅllmusterlÑnge bei 32 Ebenen
PAL_LENGTH			EQU 1024						;LÑnge der Pseudo-Palette

c_palette			EQU f_saddr+PATTERN_LENGTH ;Startadresse der Pseudo-Palette

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'NVDI-Treiber initialisieren'
						TEXT

start:
header:				bra.s continue 			;DRVR_bra:        FÅr Aufrufe von normalen Treibern
						DC.B	'NVDIDRV',0			;DRVR_magic:      ID des NVDI-Treibers
						DC.W	VERSION				;DRVR_version:    Versionsnummer im BCD-Format
						DC.W	header_end-header	;DRVR_header_len: LÑnge des Headers
						DC.W	N_SCREEN				;DRVR_type:       hier: Bildschirmtreiber
						DC.L	init					;DRVR_init:       Adresse der Installationsfkt.
						DC.L	reset					;DRVR_reset:      Adresse der Reinstallationsfkt.
						DC.L	wk_init				;DRVR_wk_init:
						DC.L	wk_reset				;DRVR_wk_reset:
						DC.L	get_opnwkinfo		;DRVR_opnwkinfo:
						DC.L	get_extndinfo		;DRVR_extndinfo:
						DC.L	get_scrninfo		;DRVR_scrninfo:
						DC.L	dev_name				;DRVR_name:
						DC.L	0,0,0,0				;DRVR_res:        reserviert
organisation:		DC.L	16777216				;DRVR_colors:     Farben
						DC.W	32						;DRVR_planes:     Planes
						DC.W	2						;DRVR_format:     Pixelformat
						DC.W	1						;DRVR_flags:      Bitverteilung
						DC.W	0,0,0					;DRVR_res00/1/2:  reserviert
header_end:

continue:			rts

;Treiber initialisieren
;Vorgaben:
;nur Register d0 wird verÑndert
;Eingaben:
;d1.l pb
;a0.l Zeiger auf nvdi_struct
;a1.l Zeiger auf Treiberstruktur DEVICE_DRIVER
;Ausgaben:
;d0.l LÑnge der Workstation oder 0L bei einem Fehler
init: 				movem.l	d0-d2/a0-a2,-(sp)

						move.l	a0,nvdi_struct
						move.l	a1,driver_struct

						; only for non-ST mode drivers: 16,256,32k,16M
						move.l	_nvdi_aes_wk(a0),aes_wk_ptr ;Zeiger auf die AES-Workstation

						movea.l	nvdi_struct,a0
						movea.l	_nvdi_load_NOD_driver(a0),a2
						lea		organisation,a0
						jsr		(a2)				;DRIVER	*load_NOD_driver( ORGANISATION *info );
						movea.l	driver_struct,a1
						move.l	a0,driver_offscreen(a1)	;kein Treiber vorhanden?
						beq.s		init_err

						bsr		save_screen_vecs
						bsr		set_screen_vecs

						movem.l	d0-a6,-(sp)
						bsr		build_color_maps	; only for >16 colours: 256,32k,16M
						bsr		init_res 		;VDI-Variablen initialisieren
						bsr		init_vt52		;Daten fÅr VT52
						movem.l	(sp)+,d0-a6

init_exit:			movem.l	(sp)+,d0-d2/a0-a2
						move.l	#WK_LENGTH+PATTERN_LENGTH+PAL_LENGTH,d0 ;LÑnge einer Workstation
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
						move.l	d2,v_cel_wr_LONG	;wg. öberlauf
						movem.w	d0-d2,V_CEL_MX.w ;V_CEL_MX, V_CEL_MY, V_CEL_WR
						move.l	#255,V_COL_BG.w ;Hinter-/Vordergrundfarbe
						move.w	#1,V_HID_CNT.w	;Cursor aus
						move.w	#256,RESERVED.w ;blinken
						move.w	#$1e1e,V_PERIOD.w ;Blinkrate des Cursors/ZÑhler
						move.l	v_bas_ad.w,V_CUR_AD.w ;Cursoradresse
						clr.l 	V_CUR_XY.w		;Cursor nach links oben
						clr.w 	V_CUR_OF.w		;Offset von v_bas_ad
						; only for drivers with VT52
						move.l	#vt_con,con_state.w
						movem.l	(sp)+,d0-d4/a0-a2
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
						move.l	#con_state,_vt52_vec_vec(a1)		;eigenen VT52-Vektor eintragen
						move.l	#vt_con,_con_vec(a1)					;Routine fÅr CON-Ausgaben
						move.l	#vt_rawcon,_rawcon_vec(a1)			;Routine fÅr RAW-Ausgaben
						rts

reset_screen_vecs:
						movea.l	nvdi_struct,a0
						movea.l	_nvdi_mouse_tab(a0),a1 ;Adresse der Maustabelle
						lea		mouse_tab,a2
						REPT 3
						move.l	(a2)+,(a1)+
						ENDM

						movea.l	_nvdi_bios_tab(a0),a1
						lea		bios_tab,a2
						REPT 5
						move.l	(a2)+,(a1)+
						ENDM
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

						move.w	#256,26-90(a0)	;work_out[13]: Anzahl der Farben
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

						move.w	#0,2-90(a0)		;work_out[1]: mehr als 32767 Farbabstufungen
						move.w	#32,8-90(a0)	;work_out[4]: Anzahl der Farbebenen
						move.w	#1,10-90(a0)	;work_out[5]: CLUT vorhanden
						move.w	#2200,12-90(a0)	;work_out[6]: Anzahl der Rasteroperationen
						move.w	#1,38-90(a0)	;work_out[19]: Clipping an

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
						lea		scrninfo(pc),a1
						move.w	(a1)+,(a0)+		;[0] Packed Pixel
						move.w	(a1)+,(a0)+ 	;[1] Software-CLUT
						move.w	(a1)+,(a0)+ 	;[2] Anzahl der Ebenen
						move.l	(a1)+,(a0)+		;[3/4] Farbanzahl
						move.w	BYTES_LIN.w,(a0)+	;[5] Bytes pro Zeile
						move.l	v_bas_ad.w,(a0)+	;[6/7] Bildschirmadresse
						addq.l	#6,a1
						move.w	(a1)+,(a0)+ 	;[8]  Bits der Rot-IntensitÑt
						move.w	(a1)+,(a0)+ 	;[9]  Bits der GrÅn-IntensitÑt
						move.w	(a1)+,(a0)+ 	;[10] Bits der Blau-IntensitÑt
						move.w	(a1)+,(a0)+ 	;[11] kein Alpha-Channel
						move.w	(a1)+,(a0)+ 	;[12] kein Genlock
						move.w	(a1)+,(a0)+ 	;[13] keine unbenutzten Bits
						move.w	(a1)+,(a0)+		;[14] Bitorganisation
						move.w 	(a1)+,(a0)+		;[15] unbenutzt

						move.w	#255,d0
scrninfo_loop:		move.w	(a1)+,(a0)+
						dbf		d0,scrninfo_loop

						movem.l	(sp)+,d0-d1/a0-a1
						rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'Daten fÅr vq_scrninfo()'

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

						DC.W 16,17,18,19,20,21,22,23 ;Bits der Rot-IntensitÑt
						DCB.W 8,-1
						DC.W 8,9,10,11,12,13,14,15 ;Bits der GrÅn-IntensitÑt
						DCB.W 8,-1
						DC.W 0,1,2,3,4,5,6,7 	;Bits der Blau-IntensitÑt
						DCB.W 8,-1
						DC.W	24,25,26,27,28,29,30,31	;Bits fÅr den Alpha-Channel
						DCB.W 8,-1
						DCB.W 16,-1 				;keine Bits fÅr Genlock
						DCB.W 32,-1 				;unbenutzte Bits

						DCB.W 156,0 				;reserviert

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;Farbpalette'

palette_data:		DC.L $ffffff,$ff0000,$ff00,$ffff00,$ff,$ff00ff,$ffff,$d5d5d5
						DC.L $838383,$ac0000,$ac00,$acac00,$ac,$ac00ac,$acac,$00
						DC.L $ffffff,$eeeeee,$dedede,$cdcdcd,$bdbdbd,$acacac,$9c9c9c,$8b8b8b
						DC.L $737373,$626262,$525252,$414141,$313131,$202020,$101010,$00
						DC.L $ff0000,$ff0010,$ff0020,$ff0031,$ff0041,$ff0052,$ff0062,$ff0073
						DC.L $ff008b,$ff009c,$ff00ac,$ff00bd,$ff00cd,$ff00de,$ff00ee,$ff00ff
						DC.L $ee00ff,$de00ff,$cd00ff,$bd00ff,$ac00ff,$9c00ff,$8b00ff,$7300ff
						DC.L $6200ff,$5200ff,$4100ff,$3100ff,$2000ff,$1000ff,$ff,$10ff
						DC.L $20ff,$31ff,$41ff,$52ff,$62ff,$73ff,$8bff,$9cff
						DC.L $acff,$bdff,$cdff,$deff,$eeff,$ffff,$ffee,$ffde
						DC.L $ffcd,$ffbd,$ffac,$ff9c,$ff8b,$ff73,$ff62,$ff52
						DC.L $ff41,$ff31,$ff20,$ff10,$ff00,$10ff00,$20ff00,$31ff00
						DC.L $41ff00,$52ff00,$62ff00,$73ff00,$8bff00,$9cff00,$acff00,$bdff00
						DC.L $cdff00,$deff00,$eeff00,$ffff00,$ffee00,$ffde00,$ffcd00,$ffbd00
						DC.L $ffac00,$ff9c00,$ff8b00,$ff7300,$ff6200,$ff5200,$ff4100,$ff3100
						DC.L $ff2000,$ff1000,$bd0000,$bd0010,$bd0020,$bd0031,$bd0041,$bd0052
						DC.L $bd0062,$bd0073,$bd008b,$bd009c,$bd00ac,$bd00bd,$ac00bd,$9c00bd
						DC.L $8b00bd,$7300bd,$6200bd,$5200bd,$4100bd,$3100bd,$2000bd,$1000bd
						DC.L $bd,$10bd,$20bd,$31bd,$41bd,$52bd,$62bd,$73bd
						DC.L $8bbd,$9cbd,$acbd,$bdbd,$bdac,$bd9c,$bd8b,$bd73
						DC.L $bd62,$bd52,$bd41,$bd31,$bd20,$bd10,$bd00,$10bd00
						DC.L $20bd00,$31bd00,$41bd00,$52bd00,$62bd00,$73bd00,$8bbd00,$9cbd00
						DC.L $acbd00,$bdbd00,$bdac00,$bd9c00,$bd8b00,$bd7300,$bd6200,$bd5200
						DC.L $bd4100,$bd3100,$bd2000,$bd1000,$730000,$730010,$730020,$730031
						DC.L $730041,$730052,$730062,$730073,$620073,$520073,$410073,$310073
						DC.L $200073,$100073,$73,$1073,$2073,$3173,$4173,$5273
						DC.L $6273,$7373,$7362,$7352,$7341,$7331,$7320,$7310
						DC.L $7300,$107300,$207300,$317300,$417300,$527300,$627300,$737300
						DC.L $736200,$735200,$734100,$733100,$732000,$731000,$410000,$410010
						DC.L $410020,$410031,$410041,$310041,$200041,$100041,$41,$1041
						DC.L $2041,$3141,$4141,$4131,$4120,$4110,$4100,$104100
						DC.L $204100,$314100,$414100,$413100,$412000,$411000,$00,$00


	; VT52
	INCLUDE "MFM16MVT.S"

	; Sprite (mouse pointer)
	INCLUDE "MFM16MSP.S"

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

						; Bei 16M Farben wird ein "normal" groûer Pixel angenommen
						move.w	#278,pixw		; Pixel-Breite in Êm
						move.w	#278,pixh		; Pixel-Hîhe in Êm

						move.l	vram,v_bas_ad.w ;Bildadresse
						move.w	#32,PLANES.w	;Anzahl der Bildebenen
						move.w	line_width,d2	;Bytes pro Zeile
						move.w	d2,WIDTH.w		;Bytes pro Zeile
						move.w	d2,BYTES_LIN.w ;Bytes pro Zeile

						movem.l	(sp)+,d0-d2/a0
						rts

		; Initialise runtime generated colour tables
		; only for >16 colours drivers: 256,32k,16M (identical function)
		; (Other modes have fixed tables)

build_color_maps:	movem.l	d0/a0-a2,-(sp)
						movea.l	nvdi_struct,a2
						movea.l	_nvdi_colmaptab(a2),a2

						movea.l	_color_map_ptr(a2),a0
						lea		color_map,a1
						moveq		#63,d0
copy_map_loop:		move.l	(a0)+,(a1)+
						dbra		d0,copy_map_loop

						movea.l	_color_remap_ptr(a2),a0
						lea		color_remap(pc),a1
						moveq		#63,d0
copy_remap_loop:	move.l	(a0)+,(a1)+
						dbra		d0,copy_remap_loop

						movem.l	(sp)+,d0/a0-a2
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
wk_init:				tst.l		aes_wk_ptr
						bne.s		wk_init_res
						move.l	a6,aes_wk_ptr

wk_init_res:		move.l	x_res,res_x(a6) ;Auflîsung
						move.w	#31,planes(a6)	;Anzahl der Bildebenen -1
						move.w	#255,colors(a6) ;hîchste Farbnummer
						clr.w 	res_ratio(a6)	;SeitenverhÑltnis
						move.l	res_x(a6),clip_xmax(a6) ;clip_xmax/clip_ymax

						; only for drivers with VT52: all non-ST modes and monochrome
						move.l	p_escapes(a6),escape_ptr
						move.l	#v_escape,p_escapes(a6)

						; only for non-ST mode drivers: 16,256,32k,16M
						move.l	p_bitblt(a6),bitblt_ptr

						rts

;Workstation entfernen
;Vorgaben:
;kein Register darf verÑndert werden
;Eingaben:
;a6.l Workstation
;Ausgaben:
;-
wk_reset:			cmpa.l	aes_wk_ptr(pc),a6
						bne.s		wk_reset_exit
						clr.l		aes_wk_ptr
wk_reset_exit:		rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'Bitblocktransfer'
						; only for non-ST mode drivers: 16,256,32k,16M

;Bitblocktransfer
;Vorgaben:
;Register d0-a6 dÅrfen verÑndert werden
;Eingaben:
;d0.w xq
;d1.w yq
;d2.w xz
;d3.w yz
;d4.w Breite - 1 (dx)
;d5.w Hîhe - 1 (dy)
;d7.w VerknÅpfungsmodus
;a0.l Quellblockadresse
;a1.l Zielblockadresse
;a2.w Bytes pro Quellzeile
;a3.w Bytes pro Zielzeile
;Ausgaben:
;-
bitblt_in:			movea.l	aes_wk_ptr(pc),a6

						move.w	d7,r_wmode(a6)
						move.l	a0,r_saddr(a6)
						move.l	a1,r_daddr(a6)
						move.w	a2,r_swidth(a6)
						move.w	a3,r_dwidth(a6)
						move.w	planes(a6),d6
						move.w	d6,r_splanes(a6)
						move.w	d6,r_dplanes(a6)

						movea.l	bitblt_ptr(pc),a4
						jmp		(a4)

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

						DATA

dev_name:			DC.B	'Mac 16M Farben',0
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

		; only for 16M driver
v_cel_wr_LONG:		DS.L 1						;Langwort statt V_CEL_WR

		; runtime generated colour tables for modes 256,32k,16M
color_map:			DS.B 256						;Farbumwandlungstabelle fÅr 256 Farben
color_remap:		DS.B 256						;Umwandlung von Farbebenenflag zu Farbnummer

		; only for non-ST mode drivers: 16,256,32k,16M. Not for 2,4IP,16IP
bitblt_ptr:			DS.L 1
aes_wk_ptr: 		DS.L 1						;Zeiger auf die AES-Workstation

		; only for drivers with VT52
escape_ptr:			DS.L 1
bios_tab:			DS.L 5						;alte NVDI-Bios-Vektoren

		; only for drivers with draw_sprite
mouse_tab:			DS.L 4						;alte Vektoren in mouse_tab
mouse_len:			DS.W 1
mouse_addr: 		DS.L 1
mouse_stat: 		DS.W 1
mouse_savebuf: 	DS.B 64*16

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

						END
