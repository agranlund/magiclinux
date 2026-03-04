;VT52-Emulator an die gew„hlte Aufl”sung anpassen
;kein Register wird zerst”rt
init_vt52:			movem.l	d0-d4/a0-a2,-(sp)
						movea.l	nvdi_struct,a0
						movea.l	_nvdi_sys_font_info(a0),a0	;Zeiger auf Informationen ber den Systemfont

						movem.w	x_res,d0-d1 	;xres,yres
						addq.w	#1,d0
						addq.w	#1,d1
						move.w	line_width,d2
						move.w	d0,V_REZ_HZ.w	;Sichbare Breite in Pixeln
						move.w	d1,V_REZ_VT.w	;Sichbare H”he in Zeilen
						move.w	d1,V_REZ_VT.w	;Sichbare H”he in Zeilen
						movea.l	_sf_font_hdr_ptr(a0),a1	;Zeiger auf die Systemfont-Header
						lea		88(a1),a1		;8*8 Systemfont
						cmpi.w	#400,d1			;weniger als 400 Zeilen?
						blt.s 	init_vt52_font
						lea		88(a1),a1 		;8*16 Systemfont
init_vt52_font:	move.l	dat_table(a1),V_FNT_AD.w ;Adresse des Fontimage
						move.l	off_table(a1),V_OFF_AD.w ;Adresse der HOT
						move.w	#256,V_FNT_WD.w ;Breite des Fontimages in Bytes
						move.l	#$ff0000,V_FNT_ND.w ;Nummer des letzten/ersten Zeichens
						move.w	form_height(a1),d3 ;Zeichenh”he
						move.w	d3,V_CEL_HT.w	;Zeichenh”he
						lsr.w 	#3,d0
						subq.w	#1,d0 			;Textspaltenanzahl -1
						divu		d3,d1
						subq.w	#1,d1 			;Textzeilenanzahl -1
						mulu		d3,d2 			;Bytes pro Textzeile
						movem.w	d0-d2,V_CEL_MX.w ;V_CEL_MX, V_CEL_MY, V_CEL_WR
						move.l	#1,V_COL_BG.w ;Hinter-/Vordergrundfarbe (0x204a)
						move.w	#1,V_HID_CNT.w ;TOS-Cursor aus!
						move.w	#256,RESERVED.w ;blinken
						move.w	#$1e1e,V_PERIOD.w ;Blinkrate des Cursors/Z„hler
						move.l	v_bas_ad.w,V_CUR_AD.w ;Cursoradresse
						clr.l 	V_CUR_XY.w		;Cursor nach links oben
						clr.w 	V_CUR_OF.w		;Offset von v_bas_ad
						move.l	#vtm_con,con_state		; standard CON output, no pending Esc sequence
						movea.l	nvdi_bios_tab(pc),a1
						move.l	#vtm_con,_con_vec(a1)
						move.l	#vtm_rawcon,_rawcon_vec(a1)
						movem.l	(sp)+,d0-d4/a0-a2
						rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

;Cursor positionieren
;Eingabe
;d0 Textspalte
;d1 Textzeile
;Ausgabe
;a1 Cursoradresse
;zerst”rt werden d0-d2
set_cursor_xy: 	bsr		cursor_off
set_cur_clipx1:	move.w	V_CEL_MX.w,d2
						tst.w 	d0
						bpl.s 	set_cur_clipx2
						moveq 	#0,d0
set_cur_clipx2:	cmp.w 	d2,d0
						ble.s 	set_cur_clipy1
						move.w	d2,d0
set_cur_clipy1:	move.w	V_CEL_MY.w,d2
						tst.w 	d1
						bpl.s 	set_cur_clipy2
						moveq 	#0,d1
set_cur_clipy2:	cmp.w 	d2,d1
						ble.s 	set_cursor
						move.w	d2,d1
set_cursor: 		movem.w	d0-d1,V_CUR_XY0.w
						movea.l	v_bas_ad.w,a1
						mulu		V_CEL_WR.w,d1
						adda.l	d1,a1 			;Zeilenadresse
						adda.w	d0,a1 			;Cursoradresse
						adda.w	V_CUR_OF.w,a1	;Offset
						move.l	a1,V_CUR_AD.w
						bra.s 	cursor_on

;Cursor ausschalten
cursor_off: 		addq.w	#1,V_HID_CNT.w	;Hochz„hlen
						cmpi.w	#1,V_HID_CNT.w
						bne.s 	cursor_off_exit
						bclr		#CURSOR_STATE,RESERVED.w ;Cursor sichtbar ?
						bne.s 	cursor
cursor_off_exit:	rts

;Cursor einschalten
cursor_on:			cmpi.w	#1,V_HID_CNT.w
						bcs.s 	cursor_on_exit2
						bhi.s 	cursor_on_exit1
						move.b	V_PERIOD.w,V_CUR_CT.w
						bsr.s 	cursor
						bset		#CURSOR_STATE,RESERVED.w ;Cursor sichtbar
cursor_on_exit1:	subq.w	#1,V_HID_CNT.w
cursor_on_exit2:	rts


vbl_cursor:			btst		#CURSOR_BL,RESERVED.w ;Blinken ein ?
						beq.s 	vbl_no_bl
						bchg		#CURSOR_STATE,RESERVED.w
						bra.s 	cursor
vbl_no_bl:			bset		#CURSOR_STATE,RESERVED.w
						beq.s 	cursor
						rts

;Cursor zeichnen
cursor:				movem.l	d0/a0-a2,-(sp)
						moveq 	#16,d0
						sub.w 	V_CEL_HT.w,d0
						add.w 	d0,d0
						add.w 	d0,d0 			;(16 - Zeichenh”he) * 4
						lea		cursor_jmp(pc,d0.w),a0 ;Sprungadresse

						movea.l	V_CUR_AD.w,a1	;Cursoradresse
						movea.w	BYTES_LIN.w,a2 ;Bytes pro Zeile
						jmp		(a0)
cursor_jmp: 		REPT 15
						not.b 	(a1)
						adda.w	a2,a1
						ENDM
						not.b 	(a1)
						movem.l	(sp)+,d0/a0-a2
cursor_exit:		rts


;BEL, Klingelzeichen
vt_bel:				btst		#2,conterm.w	;Glocke an ?
						beq.s 	cursor_exit
						movea.l	bell_hook.w,a0
						jmp		(a0)


;BACKSPACE, ein Zeichen zurck
;d0 Textspalte
;d1 Textzeile
vt_bs:				movem.w	V_CUR_XY0.w,d0-d1
						subq.w	#1,d0 			;eine Spalte zurck
						bra		set_cursor_xy
;HT
;d0 Textspalte
;d1 Textzeile
vt_ht:				andi.w	#$fff8,d0		;maskieren
						addq.w	#8,d0 			;n„chster Tabulator
						bra		set_cursor_xy
;LINEFEED, n„chste Zeile
;d1 Textzeile
vt_lf:				pea		cursor_on(pc)
						bsr		cursor_off
						sub.w 	V_CEL_MY.w,d1
						beq		scroll_up_page
						move.w	V_CEL_WR.w,d1	;d1: High-Word=0 ! (durch movem.w)
						add.l 	d1,V_CUR_AD.w	;n„chste Textzeile
						addq.w	#1,V_CUR_XY1.w
						rts
;RETURN, Zeilenanfang
;d0 Textspalte
vt_cr:				bsr		cursor_off
						pea		cursor_on(pc)
						movea.l	V_CUR_AD.w,a1
;Cursor an den Zeilenanfang setzen
;Eingabe
;d0 Cursorspalte
;a1 Cursoradresse
;Ausgabe
;a1 neue Cursoradresse
;zerst”rt werden d0/d2
set_x0:				suba.w	d0,a1
						move.l	a1,V_CUR_AD.w
						clr.w 	V_CUR_XY0.w
						rts

;ESC
vt_esc:				move.l	#vt_esc_seq,con_state.w ;Sprungadresse
						rts

vt_control: 		cmpi.w	#27,d1
						beq.s 	vt_esc
						subq.w	#7,d1
						subq.w	#6,d1
						bhi.s 	vt_c_exit
						move.l	#vtm_con,con_state.w		; end of Esc sequence
						add.w 	d1,d1
						move.w	vt_c_tab(pc,d1.w),d2
						movem.w	V_CUR_XY0.w,d0-d1 ;Textspalte/-zeile
						jmp		vt_c_tab(pc,d2.w)
vt_c_exit:			rts

						DC.W vt_bel-vt_c_tab 	;7  BEL
						DC.W vt_bs-vt_c_tab		;8  BS
						DC.W vt_ht-vt_c_tab		;9  HT
						DC.W vt_lf-vt_c_tab		;10 LF
						DC.W vt_lf-vt_c_tab		;11 VT
						DC.W vt_lf-vt_c_tab		;12 FF
vt_c_tab:			DC.W vt_cr-vt_c_tab		;13 CR


*
* con_state callback, gets character in d1.b
*

vtm_con:				cmpi.w	#32,d1			;Steuerzeichen ?
						blt.s 	vt_control

*
* rawcon callback, gets character in d1.b
*

vtm_rawcon:			movea.l	V_FNT_AD.w,a0	;Fontimageadresse
						movea.l	V_CUR_AD.w,a1	;Cursoradresse
						adda.w	d1,a0 			;Adresse des Zeichens
						moveq 	#16,d0			;Zeichenh”he 16 (High = 0 !!)
						move.w	BYTES_LIN.w,d2 ;Bytes pro Zeile
						move.b	#4,V_CUR_CT.w	;Z„hler auf 4 -> keinen Cursor zeichnen
						bclr		#CURSOR_STATE,RESERVED.w ;Cursor nicht sichtbar

						move.l	V_COL_BG.w,d1				; Hiword: bg, Loword: fg colour
						btst		#INVERSE,RESERVED.w		; inverted?
						beq.s 	vtak_1						; no
						swap 		d1								; switch fg and bg colour
vtak_1:
						subq.l	#1,d1
						beq.s 	vtak_b_on_w					; black on white
						addq.l	#1,d1
						swap d1
						subq.l	#1,d1
						beq		vtak_w_on_b					; white on black
						addq.l 	#1,d1
						beq	 	vtak_w						; white
						bra		vtak_b						; black

*
* Used in mode black-on-white
*

vtak_b_on_w:
						sub.w 	V_CEL_HT.w,d0	;Zeichenh”he 16 ?
						beq.s 	vtm_charx_jmp
						add.w 	d0,d0
						move.w	d0,d1
						add.w 	d0,d0
						add.w 	d1,d0 			;(16-Zeichenh”he)*6
						suba.w	vtm_charx_jmp(pc,d0.w),a0
						jmp		vtm_charx_jmp-2(pc,d0.w)
vtm_charx_jmp: 	move.b	(a0),(a1)		;Byte bertragen
						adda.w	d2,a1 			;n„chste Bildschirmzeile
						move.b	256(a0),(a1)
						adda.w	d2,a1
						move.b	512(a0),(a1)
						adda.w	d2,a1
						move.b	768(a0),(a1)
						adda.w	d2,a1
						move.b	1024(a0),(a1)
						adda.w	d2,a1
						move.b	1280(a0),(a1)
						adda.w	d2,a1
						move.b	1536(a0),(a1)
						adda.w	d2,a1
						move.b	1792(a0),(a1)
						adda.w	d2,a1
						move.b	2048(a0),(a1)
						adda.w	d2,a1
						move.b	2304(a0),(a1)
						adda.w	d2,a1
						move.b	2560(a0),(a1)
						adda.w	d2,a1
						move.b	2816(a0),(a1)
						adda.w	d2,a1
						move.b	3072(a0),(a1)
						adda.w	d2,a1
						move.b	3328(a0),(a1)
						adda.w	d2,a1
						move.b	3584(a0),(a1)
						adda.w	d2,a1
						move.b	3840(a0),(a1)
vtm_n_column:		move.w	V_CUR_XY0.w,d0				; UNUSED LABEL
						cmp.w 	V_CEL_MX.w,d0	;letzte Spalte ?
						bge.s		vtm_l_column
						addq.l	#1,V_CUR_AD.w	;n„chste Spalte
						addq.w	#1,V_CUR_XY0.w
						rts

vtm_l_column:		btst		#WRAP,RESERVED.w ;Wrapping ein ?
						beq.s 	vtm_con_exit
						addq.w	#1,V_HID_CNT.w	;Cursor sperren
vtm_l_column2: 	sub.l 	d0,V_CUR_AD.w	;Zeilenanfang (d0: High-Word=0 !)		UNUSED LABEL
						clr.w 	V_CUR_XY0.w
						move.w	V_CUR_XY1.w,d1
						pea		vtm_con_exit2(pc)
						cmp.w 	V_CEL_MY.w,d1	;letzte Zeile (Scrolling) ?
						bge		scroll_up_page
						addq.l	#4,sp 			;Stack korrigieren
						move.w	V_CEL_WR.w,d0	;Bytes pro Textzeile (d0: High-Word=0!)
						add.l 	d0,V_CUR_AD.w	;n„chste Textzeile
						addq.w	#1,V_CUR_XY1.w
vtm_con_exit2: 	subq.w	#1,V_HID_CNT.w	;Cursor zulassen
vtm_con_exit:		rts

*
* Used in mode black-on-white-inverted
*

vtak_w_on_b:		sub.w 	V_CEL_HT.w,d0	;Zeichenh”he 16 ?
						beq.s 	vtm_charrev16
						add.w 	d0,d0
						move.w	d0,d1
						add.w 	d0,d0
						add.w 	d0,d0
						add.w 	d1,d0 			;(16-Zeichenh”he) * 10
						suba.w	vtm_charrev16(pc,d0.w),a0
						jmp		vtm_charrev16-2(pc,d0.w)
vtm_charrev16: 	move.b	(a0),d1			;Zeile bertragen (8 bytes machine code)
						not.b 	d1 				;invertieren
						move.b	d1,(a1)			;ausgeben
						adda.w	d2,a1 			;n„chste Bilschirmzeile

						move.b	256(a0),d1		; store one line (10 bytes machine code)
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1

						move.b	512(a0),d1		; store one line (10 bytes machine code)
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	768(a0),d1		; ...
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	1024(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	1280(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	1536(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	1792(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	2048(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	2304(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	2560(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	2816(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	3072(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	3328(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	3584(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						adda.w	d2,a1
						move.b	3840(a0),d1
						not.b 	d1
						move.b	d1,(a1)
						move.w	V_CUR_XY0.w,d0
						cmp.w 	V_CEL_MX.w,d0	;letzte Spalte ?
						bge		vtm_l_column
						addq.l	#1,V_CUR_AD.w	;n„chste Spalte
						addq.w	#1,V_CUR_XY0.w
						rts

*
* Used in mode black-on-black or white-on-white
*

vtak_w:
						moveq		#0,d1
						bra.s		vtm_invis
vtak_b:
						moveq		#-1,d1			; black
vtm_invis:			sub.w 	V_CEL_HT.w,d0	;Zeichenh”he 16 ?
						beq.s 	vtm_invis16		; ja
						add.w 	d0,d0				; d0 = charh * 2
						add.w 	d0,d0				; d0 = charh * 4
						jmp		vtm_invis16(pc,d0.w)
vtm_invis16:
						REPT 15
				 		move.b	d1,(a1)			;ausgeben
						adda.w	d2,a1 			;n„chste Bilschirmzeile
						ENDM

						move.b	d1,(a1)

						move.w	V_CUR_XY0.w,d0
						cmp.w 	V_CEL_MX.w,d0	;letzte Spalte ?
						bge		vtm_l_column
						addq.l	#1,V_CUR_AD.w	;n„chste Spalte
						addq.w	#1,V_CUR_XY0.w
						rts

;d0 (16 - Zeichen”he) * 2
;a1 Cursoradresse
;a2 Bytes pro Zeile
vtc_bg_white:		moveq 	#0,d1
						bra.s 	vtc_bg
vtc_bg_black:		moveq 	#-1,d1
vtc_bg:				add.w 	d0,d0
						beq.s 	vtc_bg16
						jmp		vtc_bg16(pc,d0.w)
vtc_bg16:			REPT 15
						move.b	d1,(a1)
						adda.w	a2,a1
						ENDM
						move.b	d1,(a1)
						lsr.w 	#1,d0
						rts


;;;;;;;;;;;;;;;;;;;;;;;
;ESC SEQUENZ abarbeiten
;;;;;;;;;;;;;;;;;;;;;;;
vt_esc_seq: 		cmpi.w	#89,d1			;ESC Y ?
						beq		vt_seq_Y
						move.w	d1,d2

						movem.w	V_CUR_XY0.w,d0-d1 ;Textspalte/-zeile
						movea.l	V_CUR_AD.w,a1	;Cursoradresse
						movea.w	BYTES_LIN.w,a2 ;Bytes pro Zeile
						move.l	#vtm_con,con_state.w		; end of Esc sequence

vt_seq_tA:			subi.w	#65,d2			;>=65 & <= 77 ?
						cmpi.w	#12,d2
						bhi.s 	vt_seq_tb
						add.w 	d2,d2
						move.w	vt_seq_tab1(pc,d2.w),d2
						jmp		vt_seq_tab1(pc,d2.w)

vt_seq_tb:			subi.w	#33,d2			;>=98 & <= 119 ?
						cmpi.w	#21,d2
						bhi.s 	vt_seq_exit
						add.w 	d2,d2
						move.w	vt_seq_tab2(pc,d2.w),d2
						jmp		vt_seq_tab2(pc,d2.w)
;Beendet bei falschen Opcode
vt_seq_exit:		rts

vt_seq_tab1:		DC.W vt_seq_A-vt_seq_tab1
						DC.W vt_seq_B-vt_seq_tab1
						DC.W vt_seq_C-vt_seq_tab1
						DC.W vt_seq_D-vt_seq_tab1
						DC.W vt_seq_E-vt_seq_tab1
						DC.W vt_seq_exit-vt_seq_tab1
						DC.W vt_seq_exit-vt_seq_tab1
						DC.W vt_seq_H-vt_seq_tab1
						DC.W vt_seq_I-vt_seq_tab1
						DC.W vt_seq_J-vt_seq_tab1
						DC.W vt_seq_K-vt_seq_tab1
						DC.W vt_seq_L-vt_seq_tab1
						DC.W vt_seq_M-vt_seq_tab1

vt_seq_tab2:		DC.W vt_seq_b-vt_seq_tab2
						DC.W vt_seq_c-vt_seq_tab2
						DC.W vt_seq_d-vt_seq_tab2
						DC.W vt_seq_e-vt_seq_tab2
						DC.W vt_seq_f-vt_seq_tab2
						DC.W vt_seq_exit-vt_seq_tab2
						DC.W vt_seq_exit-vt_seq_tab2
						DC.W vt_seq_exit-vt_seq_tab2
						DC.W vt_seq_j-vt_seq_tab2
						DC.W vt_seq_k-vt_seq_tab2
						DC.W vt_seq_l-vt_seq_tab2
						DC.W vt_seq_exit-vt_seq_tab2
						DC.W vt_seq_exit-vt_seq_tab2
						DC.W vt_seq_o-vt_seq_tab2
						DC.W vt_seq_p-vt_seq_tab2
						DC.W vt_seq_q-vt_seq_tab2
						DC.W vt_seq_exit-vt_seq_tab2
						DC.W vt_seq_exit-vt_seq_tab2
						DC.W vt_seq_exit-vt_seq_tab2
						DC.W vt_seq_exit-vt_seq_tab2
						DC.W vt_seq_v-vt_seq_tab2
						DC.W vt_seq_w-vt_seq_tab2

;d0 Textspalte
;d1 Textzeile
;a1 Cursoradresse
;a2 Bytes pro Zeile

; ALPHA CURSOR UP (VDI 5, ESCAPE 4)/ Cursor up (VT 52 ESC A)
v_curup:
vt_seq_A:			subq.w	#1,d1
						bra		set_cursor_xy
;ALPHA CURSOR DOWN (VDI 5,ESCAPE 5)/ Cursor down (VT52 ESC B)
v_curdown:
vt_seq_B:			addq.w	#1,d1
						bra		set_cursor_xy
; ALPHA CURSOR RIGHT (VDI 5, ESCAPE 6)/ Cursor right (VT52 ESC C)

v_curright:
vt_seq_C:			addq.w	#1,d0
						bra		set_cursor_xy
; ALPHA CURSOR LEFT (VDI 5, ESCAPE 7)/ Cursor left (VT52 ESC D)
v_curleft:
vt_seq_D:			subq.w	#1,d0
						bra		set_cursor_xy
;Clear screen (VT52 ESC E)
vt_seq_E:			bsr		cursor_off
						bsr		clear_screen
						bra.s 	vt_seq_H_in
; HOME ALPHA CURSOR (VDI 5, ESCAPE 8)/ Home Cursor (VT52 ESC H)
v_curhome:
vt_seq_H:			bsr		cursor_off
vt_seq_H_in:		clr.l 	V_CUR_XY0.w
						movea.l	v_bas_ad.w,a1
						adda.w	V_CUR_OF.w,a1
						move.l	a1,V_CUR_AD.w
						bra		cursor_on
;Cursor up and insert (VT52 ESC I)
vt_seq_I:			pea		cursor_on(pc)
						bsr		cursor_off
						subq.w	#1,d1 			;Cursor bereits in der obersten Zeile ?
						blt		scroll_down_page
						suba.w	V_CEL_WR.w,a1	;eine Zeile nach oben
						move.l	a1,V_CUR_AD.w
						move.w	d1,V_CUR_XY1.w
						rts
; ERASE TO END OF ALPHA SRCEEN (VDI 5, ESCAPE 9)/ Erase to end of page (VT52 ESC J)
v_eeos:
vt_seq_J:			bsr.s 	vt_seq_K 		;Bis zum Zeilenende l”schen
						move.w	V_CUR_XY1.w,d1 ;Textzeile
						move.w	V_CEL_MY.w,d2	;maximale Textzeile
						sub.w 	d1,d2 			;Anzahl der zu l”schenden Textzeilen
						beq.s 	vt_seq_J_exit
						movem.l	d2-d7/a1-a6,-(sp)
						movea.l	v_bas_ad.w,a1
						adda.w	V_CUR_OF.w,a1
						addq.w	#1,d1
						mulu		V_CEL_WR.w,d1
						adda.l	d1,a1 			;Startadresse
						move.w	d2,d7
						mulu		V_CEL_HT.w,d7
						subq.w	#1,d7 			;Anzahl der zu l”schenden Bildzeilen -1
						bra		clear_lines 	;Zeilen l”schen/Register zurck
vt_seq_J_exit: 	rts
; ERASE TO END OF ALPHA TEXT LINE (VDI 5, ESCAPE 10)
v_eeol:
;Clear to end of line (VT52 ESC K)
vt_seq_K:			bsr		cursor_off
						move.w	V_CEL_MX.w,d2
						sub.w 	d0,d2 			;Anzahl der zu l”schenden Zeichen
						bsr		clear_line_part
						bra		cursor_on
;Insert line (VT52 ESC I)
vt_seq_L:			pea		cursor_on(pc)
						bsr		cursor_off
						bsr		set_x0			;Cursor an Zeilenanfang
						movem.l	d2-d7/a1-a6,-(sp) ;Register sichern

						move.w	V_CEL_MY.w,d7
						move.w	d7,d5
						sub.w 	d1,d7 			;letzte Zeile ?
						beq.s 	vt_seq_L_exit
						move.w	V_CEL_WR.w,d6	;Bytes pro Textzeile
						mulu		d6,d5
						movea.l	v_bas_ad.w,a0
						adda.w	V_CUR_OF.w,a0
						adda.l	d5,a0 			;Quelladresse
						lea		0(a0,d6.w),a1	;Zieladresse
						mulu		d6,d7 			;Anzahl der Bytes
						divu		#SCROLL_LINE,d7 ;320-Byte-Z„hler
						subq.w	#1,d7 			;wegen dbf
						bsr		scroll_down
vt_seq_L_exit: 	movea.l	V_CUR_AD.w,a1	;Startadresse
						bra		clear_line2 	;Zeile l”schen/ Register zurck

;Delete Line (VT52 ESC M)
vt_seq_M:			pea		cursor_on(pc)
						bsr		cursor_off
						bsr		set_x0			;Cursor an Zeilenanfang
						movem.l	d2-d7/a1-a6,-(sp) ;Register sichern
						move.w	V_CEL_MY.w,d7
						sub.w 	d1,d7 			;nur letzte Zeile l”schen ?
						beq		clear_line2
						move.w	V_CEL_WR.w,d6	;Bytes pro Buchstabenzeile
						lea		0(a1,d6.w),a0	;Quelladresse
						mulu		d6,d7 			;Anzahl der Bytes
						divu		#SCROLL_LINE,d7 ;320-Byte-Z„hler
						subq.w	#1,d7 			;wegen dbf
						bra		scroll_up2		;Scrollen/l”schen/Register/Cursor an


;Set cursor position (VT52 ESC Y)
vt_seq_Y:			move.l	#vt_set_y,con_state.w ;Sprungadresse
						rts
;y-Koordinate setzen
vt_set_y:			subi.w	#32,d1
						move.w	V_CUR_XY0.w,d0
						move.l	#vt_set_x,con_state.w	; the next character sets x coordinate
						bra		set_cursor_xy
;x-Koordinate setzen
vt_set_x:			subi.w	#32,d1
						move.w	d1,d0
						move.w	V_CUR_XY1.w,d1
						move.l	#vtm_con,con_state.w		; end of Esc sequence
						bra		set_cursor_xy



;Foreground color (VT52 ESC b)
vt_seq_b:			move.l	#vt_set_b,con_state.w
						rts
vt_set_b:			and.w 	#1,d1							; fg colour is either 0 or 1
						move.w	d1,V_COL_FG.w				; store new fg colour
vt_restore_con:
						move.l	#vtm_con,con_state		; no more pending Esc sequence
						rts



;Background color (VT52 ESC c)
vt_seq_c:			move.l	#vt_set_c,con_state.w
						rts
vt_set_c:			and.w 	#1,d1							; bg colour is either 0 or 1
						move.w	d1,V_COL_BG.w				; store new bg colour
						bra.b		vt_restore_con				; no more pending Esc sequence



;Erase to start of page (VT52 ESC d)
vt_seq_d:			bsr.s 	vt_seq_o 		;ab Zeilenanfang l”schen
						move.w	V_CUR_XY1.w,d1 ;Textzeile
						beq.s 	vt_seq_d_exit
						movem.l	d2-d7/a1-a6,-(sp)
						mulu		V_CEL_HT.w,d1
						move.w	d1,d7
						subq.w	#1,d7 			;Zeilenz„hler
						movea.l	v_bas_ad.w,a1
						adda.w	V_CUR_OF.w,a1	;Seitenanfang
						bra		clear_lines 	;l”schen/Register zurck
vt_seq_d_exit: 	rts



;Show cursor (VT52 ESC e)
vt_seq_e:			tst.w 	V_HID_CNT.w
						beq.s 	vt_seq_e_exit
						move.w	#1,V_HID_CNT.w
						bra		cursor_on
vt_seq_e_exit: 	rts



;Hide cursor (VT52 ESC f)
vt_seq_f:			bra		cursor_off



;Save cursor (VT52 ESC j)
vt_seq_j:			bset		#CURSOR_SAVED,RESERVED.w
						move.l	V_CUR_XY0.w,V_SAV_XY.w
						rts



;Restore cursor (VT52 ESC k)
vt_seq_k:			movem.w	V_SAV_XY.w,d0-d1

						bclr		#CURSOR_SAVED,RESERVED.w
						bne		set_cursor_xy
						moveq 	#0,d0
						moveq 	#0,d1
						bra		set_cursor_xy
;Erase line (VT52 ESC l)
vt_seq_l:			bsr		cursor_off
						bsr		set_x0			;Zeilenanfang
						bsr		clear_line
						bra		cursor_on
;Erase to line start (VT52 ESC o)
vt_seq_o:			move.w	d0,d2
						subq.w	#1,d2 			;Spaltenanzahl -1
						bmi.s 	vt_seq_o_exit
						movea.l	v_bas_ad.w,a1
						adda.w	V_CUR_OF.w,a1
						mulu		V_CEL_WR.w,d1
						adda.l	d1,a1 			;Zeilenanfang
						bra		clear_line_part
vt_seq_o_exit: 	rts
;REVERSE VIDEO ON (VDI 5, ESCAPE 13)/Reverse video (VT52 ESC p)
v_rvon:
vt_seq_p:			bset		#INVERSE,RESERVED.w
						rts
; REVERSE VIDEO OFF (VDI 5, ESCAPE 14)/Normal Video (VT52 ESC q)
v_rvoff:
vt_seq_q:			bclr		#INVERSE,RESERVED.w
						rts
;Wrap at end of line (VT52 ESC v)
vt_seq_v:			bset		#WRAP,RESERVED.w
						rts
;Discard end of line (VT52 ESC w)
vt_seq_w:			bclr		#WRAP,RESERVED.w
						rts

scroll_up_page:	movem.l	d2-d7/a1-a6,-(sp)
						movea.l	v_bas_ad.w,a1
						adda.w	V_CUR_OF.w,a1
						movea.l	a1,a0
						move.w	V_CEL_WR.w,d7	;Bytes pro Textzeile
						adda.w	d7,a0
						mulu		V_CEL_MY.w,d7	;* Zeilenanzahl
						divu		#SCROLL_LINE,d7
						subq.w	#1,d7 			;wegen dbf
scroll_up2: 		pea		clear_line2(pc)
scroll_up:			REPT 4
						movem.l	(a0)+,d2-d6/a2-a6
						movem.l	d2-d6/a2-a6,(a1)
						movem.l	(a0)+,d2-d6/a2-a6
						movem.l	d2-d6/a2-a6,40(a1)

						lea		80(a1),a1
						ENDM
						dbra		d7,scroll_up
						swap		d7
						lsr.w 	#1,d7
						dbra		d7,scroll_upw
						rts
scroll_upw: 		move.w	(a0)+,(a1)+
						dbra		d7,scroll_upw
						rts

scroll_down_page: movem.l	d2-d7/a1-a6,-(sp)
						movea.l	v_bas_ad.w,a0
						adda.w	V_CUR_OF.w,a0
						move.w	V_CEL_WR.w,d6	;Bytes pro Textzeile
						move.w	V_CEL_MY.w,d7	;zu scrollenden Textzeilenanzahl
						mulu		d6,d7 			;zu verschiebende Byteanzahl
						lea		-40(a0,d7.l),a0 ;Ende der vorletzten Textzeile -40
						lea		40(a0,d6.w),a1 ;Ende der letzten Textzeile
						divu		#SCROLL_LINE,d7
						subq.w	#1,d7 			;wegen dbf
						bsr.s 	scroll_down2
						movea.l	v_bas_ad.w,a1
						adda.w	V_CUR_OF.w,a1
						bra.s 	clear_line2
scroll_down:		lea		-40(a0),a0
scroll_down2:		REPT 4
						movem.l	(a0),d2-d6/a2-a6
						movem.l	d2-d6/a2-a6,-(a1)
						movem.l	-40(a0),d2-d6/a2-a6
						movem.l	d2-d6/a2-a6,-(a1)
						lea		-80(a0),a0
						ENDM
						dbra		d7,scroll_down2
						swap		d7
						lea		40(a0),a0		;um die -40 zu korrigieren !
						lsr.w 	#1,d7
						dbra		d7,scroll_downw
						rts
scroll_downw:		move.w	-(a0),-(a1)
						dbra		d7,scroll_downw
						rts

;Eingabe
;a1 Zeilenadresse
clear_line: 		movem.l	d2-d7/a1-a6,-(sp)
clear_line2:		move.w	V_CEL_HT.w,d7
						subq.w	#1,d7
clear_lines:		move.w	V_CEL_MX.w,d5
						addq.w	#1,d5
						move.w	V_COL_BG.w,d6
						movea.w	BYTES_LIN.w,a2

clear_mono: 		moveq 	#0,d2
						lsr.w 	#1,d6
						negx.l	d2 				;je nach V_COL_BG schwarz oder weiž
						suba.w	d5,a2
						subq.w	#4,d5
						lsr.w 	#2,d5 			;/4
						bcc.s 	clear_mono2
						lea		clear_scr_word(pc),a3
						move.w	d5,d6
						lsr.w 	#7,d5 			;/128 Z„hler

						not.w 	d6
						and.w 	#127,d6
						add.w 	d6,d6
						lea		clear_scr_mono(pc,d6.w),a4 ;Sprungadresse
						move.w	d5,d6
						jmp		(a3)
clear_mono2:		move.w	d5,d6
						lsr.w 	#7,d5 			;/128 Z„hler
						not.w 	d6
						and.w 	#127,d6
						add.w 	d6,d6
						lea		clear_scr_mono(pc,d6.w),a3 ;Sprungadresse
;d5 Z„hler innerhalb der Zeile
;d7 Zeilenz„hler
;a2 Differenz bis zur n„chsten Zeile
;a3 Sprungadresse
clear_scrm_loop:	move.w	d5,d6
						jmp		(a3)
clear_scr_word:	move.w	d2,(a1)+
						jmp		(a4)
clear_scr_mono:	REPT 128
						move.l	d2,(a1)+
						ENDM
						dbra		d6,clear_scr_mono
						adda.w	a2,a1 			;n„chste Zeile
						dbra		d7,clear_scrm_loop
clear_lines_ex:	movem.l	(sp)+,d2-d7/a1-a6
						rts

;Bildschirm l”schen
;Eingaben
; -
;Ausgaben
;kein Register wird zerst”rt
clear_screen:		movem.l	d2-d7/a1-a6,-(sp)
						move.w	V_CEL_MY.w,d7	;Textzeilenanzahl -1
						addq.w	#1,d7
						mulu		V_CEL_HT.w,d7
						subq.w	#1,d7 			;Zeilenanzahl -1
						movea.l	v_bas_ad.w,a1
						adda.w	V_CUR_OF.w,a1	;Startadresse
						bra		clear_lines

;Bereich einer Textzeile l”schen
;Eingaben
;d2.w Spaltenanzahl -1
;a1.l Adresse
;a2.w Bytes pro Zeile
;Ausgaben
;d0-d2/a0-a1 werden zerst”rt
clear_line_part:	movem.l	d3-d6/a3-a4,-(sp)
						moveq 	#16,d0
						sub.w 	V_CEL_HT.w,d0
						add.w 	d0,d0
						move.w	V_COL_BG.w,d4	;Hintergrundfarbe
						moveq		#1,d5				;PLANES
						move.w	d5,d6
						add.w 	d5,d5 			;Planeoffset
						subq.w	#1,d6 			;Planez„hler
						movea.l	a1,a3
clear_lp_bloop:	move.w	d2,d3
						movea.l	a3,a0
						lea		vtc_bg_white(pc),a4
						lsr.w 	#1,d4
						bcc.s 	clear_lp_loop
						lea		vtc_bg_black(pc),a4
clear_lp_loop: 	movea.l	a0,a1
						jsr		(a4)
						addq.l	#1,a0
						move.l	a0,d1
						lsr.w 	#1,d1
						bcs.s 	clear_lp_dbf
						subq.l	#2,a0
						adda.w	d5,a0
clear_lp_dbf:		dbra		d3,clear_lp_loop
						addq.l	#2,a3 			;n„chste Plane
						dbra		d6,clear_lp_bloop
						movem.l	(sp)+,d3-d6/a3-a4
						rts

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

;VDI-Escapes abarbeiten
;Vorgaben:
;Register d0/a0-a1 k”nnen ver„ndert werden
;Eingaben:
;d1.l pb
;a0.l pb
;a6.l Workstation
;Ausgaben:
;-
v_escape:			movea.l	(a0),a1			;contrl
						move.w	opcode2(a1),d0 ;Unteropcode
;Opcodebereich prfen
						cmpi.w	#V_CURTEXT,d0	;v_curtext()?
						beq		v_curtext
						cmp.w 	#VQ_CURADDRESS,d0
						bhi.s 	v_escape_unof
						movem.l	d1-d7/a2-a5,-(sp)
						movem.l	pb_intin(a0),a2-a5
						add.w 	d0,d0
						move.w	v_escape_tab(pc,d0.w),d2
						movea.l	a2,a5
						movea.l	a1,a0
						movem.w	V_CUR_XY0.w,d0-d1
						movea.l	V_CUR_AD.w,a1
						movea.w	BYTES_LIN.w,a2
						jsr		v_escape_tab(pc,d2.w)
						movem.l	(sp)+,d1-d7/a2-a5
v_escape_exit: 	rts
v_escape_unof: 	movea.l	escape_ptr(pc),a1
						jmp		(a1)				;in normale Escapes einspringen

v_escape_tab:		DC.W v_escape_exit-v_escape_tab
						DC.W vq_chcells-v_escape_tab ;1
						DC.W v_exit-v_escape_tab ;2
						DC.W v_enter_cur-v_escape_tab ;3
						DC.W v_curup-v_escape_tab ;4
						DC.W v_curdown-v_escape_tab ;5
						DC.W v_curright-v_escape_tab ;6
						DC.W v_curleft-v_escape_tab ;7
						DC.W v_curhome-v_escape_tab ;8
						DC.W v_eeos-v_escape_tab ;9
						DC.W v_eeol-v_escape_tab ;10
						DC.W v_curaddress-v_escape_tab ;11
						DC.W v_curtext-v_escape_tab ;12
						DC.W v_rvon-v_escape_tab ;13
						DC.W v_rvoff-v_escape_tab ;14
						DC.W vq_curaddress-v_escape_tab ;15

; INQUIRE ADDRESSABLE ALPHA CHARACTER CELLS (VDI 5, ESCAPE 1)
vq_chcells: 		move.l	V_CEL_MX.w,d3	;Spalten / Zeilen
						addi.l	#$010001,d3
						swap		d3
						move.l	d3,(a4)
						move.w	#2,n_intout(a0) ;Eintr„ge in intout
						rts

; EXIT ALPHA MODE (VDI 5, ESCAPE 2)
v_exit:				addq.w	#1,V_HID_CNT.w	;Cursor aus
						bclr		#CURSOR_STATE,RESERVED.w
						bra		clear_screen	;Bildschirm l”schen

; ENTER ALPHA MODE (VDI 5, ESCAPE 3)
v_enter_cur:		clr.l 	V_CUR_XY0.w 	;Spalte 0/Zeile 0
						move.l	v_bas_ad.w,V_CUR_AD.w ;Adresse des Cursors
						move.l	#vtm_con,con_state.w		; standard CON output, no pending Esc sequence
						bsr		clear_screen	;Bildschirm l”schen
						bclr		#CURSOR_STATE,RESERVED.w
						move.w	#1,V_HID_CNT.w
						bra		cursor_on		;Cursor an

; DIRECT ALPHA CURSOR ADDRESS (VDI 5, ESCAPE 11)
v_curaddress:		move.w	(a5)+,d1 		;Zeile
						move.w	(a5)+,d0 		;Spalte
						subq.w	#1,d0
						subq.w	#1,d1
						bra		set_cursor_xy

; OUTPUT CURSOR ADDRESSABLE ALPHA TEXT (VDI 5, ESCAPE 12)
v_curtext:			movem.l	d1-d3/a2-a3,-(sp)
						movea.l	pb_intin(a0),a3 ;intin
						move.w	n_intin(a1),d3 ;Zeichenanzahl
						subq.w	#1,d3 			;zu wenig Zeichen ?
						bmi.s 	v_curtext_exit
v_curtext_loop:	move.w	(a3)+,d1 		;Zeichen
						movea.l	con_state.w,a0	;Sprungadresse
						jsr		(a0)
						dbra		d3,v_curtext_loop
v_curtext_exit:	movem.l	(sp)+,d1-d3/a2-a3
						rts

; INQUIRE CURRENT ALPHA CURCOR ADDRESS (VDI 5, ESCAPE 15)
vq_curaddress: 	addq.w	#1,d0
						addq.w	#1,d1
						move.w	d1,(a4)+ 		;intout[0] = Zeile;
						move.w	d0,(a4)+ 		;intout[1] = Spalte;
						move.w	#2,n_intout(a0) ;Eintr„ge in intout
						rts
