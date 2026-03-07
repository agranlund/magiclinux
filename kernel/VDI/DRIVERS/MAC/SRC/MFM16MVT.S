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
						movea.l	_sf_font_hdr_ptr(a0),a1	;Zeiger auf die Systemfont-Header
						lea		88(a1),a1		;8*8-Systemzeichensatz
						cmpi.w	#400,d1			;weniger als 400 Zeilen?
						blt.s 	init_vt52_font
						lea		88(a1),a1 		;8*16-Systemzeichensatz
init_vt52_font:	move.l	dat_table(a1),V_FNT_AD.w ;Adresse des Fontimage
						move.l	off_table(a1),V_OFF_AD.w ;Adresse der HOT
						move.w	#256,V_FNT_WD.w ;Breite des Fontimages in Bytes
						move.l	#$ff0000,V_FNT_ND.w ;Nummer des letzten/ersten Zeichens
						move.w	form_height(a1),d3 ;Zeichenh”he
						move.w	d3,V_CEL_HT.w	;Zeichenh”he
						lsr.w 	#3,d0
						subq.w	#1,d0 			;Textspaltenanzahl - 1
						divu		d3,d1
						subq.w	#1,d1 			;Textzeilenanzahl - 1
						mulu		d3,d2 			;Bytes pro Textzeile
						move.l	d2,v_cel_wr_LONG	;wg. šberlauf
						movem.w	d0-d2,V_CEL_MX.w ;V_CEL_MX, V_CEL_MY, V_CEL_WR
						move.l	#255,V_COL_BG.w ;Hinter-/Vordergrundfarbe
						move.w	#1,V_HID_CNT.w	;Cursor aus
						move.w	#256,RESERVED.w ;blinken
						move.w	#$1e1e,V_PERIOD.w ;Blinkrate des Cursors/Z„hler
						move.l	v_bas_ad.w,V_CUR_AD.w ;Cursoradresse
						clr.l 	V_CUR_XY.w		;Cursor nach links oben
						clr.w 	V_CUR_OF.w		;Offset von v_bas_ad
						move.l	#vt_con,con_state.w
						movem.l	(sp)+,d0-d4/a0-a2
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;GEMDOS\BIOS\XBIOS'

;Cursor positionieren
;Eingabe
;d0 Textspalte
;d1 Textzeile
;Ausgabe
;a1 Cursoradresse
;zerst”rt werden d0-d2
set_cursor_xy: 	bsr.s 	cursor_off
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
						moveq		#0,d2
						move.w	d1,d2
						MC68020
						mulu.l	v_cel_wr_LONG(pc),d2
						MC68000
						adda.l	d2,a1 			;Zeilenadresse
						lsl.w 	#5,d0
						adda.w	d0,a1 			;Zieladresse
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

vbl_cursor: 		btst		#CURSOR_BL,RESERVED.w ;Blinken ein ?
						beq.s 	vbl_no_bl
						bchg		#CURSOR_STATE,RESERVED.w
						bra.s 	cursor
vbl_no_bl:			bset		#CURSOR_STATE,RESERVED.w
						beq.s 	cursor
						rts

;Cursor zeichnen
cursor:				movem.l	d0-d1/a1/a4-a5,-(sp)

						moveq 	#16,d0
						sub.w 	V_CEL_HT.w,d0
						add.w 	d0,d0
						move.w	d0,d1
						add.w 	d0,d0 			;(16 - Zeichenh”he) * 6
						add.w 	d1,d0

						movea.l	V_CUR_AD.w,a1	;Cursoradresse
						moveq 	#-32,d1
						add.w 	BYTES_LIN.w,d1 ;Bytes pro Zeile
						jmp		cursor_jmp(pc,d0.w)
cursor_jmp: 		REPT 15
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						adda.w	d1,a1
						ENDM
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+
						not.l 	(a1)+

						movem.l	(sp)+,d0-d1/a1/a4-a5
cursor_exit:		rts

;BEL, Klingelzeichen
vt_bel:				btst		#2,conterm.w	;Glocke an ?
						beq.s 	cursor_exit
						movea.l	bell_hook.w,a0
						jmp		(a0)

						DC.L 'XBRA'
						DC.L 'NVDI'
						DC.L 0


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
						move.l	v_cel_wr_LONG(pc),d0
						add.l 	d0,V_CUR_AD.w	;n„chste Textzeile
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
set_x0:				lsl.w 	#5,d0
						suba.w	d0,a1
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
						move.l	#vt_con,con_state.w ;Sprungadresse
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

vt_con:				cmpi.w	#32,d1			;Steuerzeichen ?
						blt.s 	vt_control
vt_rawcon:			movea.l	V_CUR_AD.w,a1	;Cursoradresse
						moveq 	#-32,d2
						add.w 	BYTES_LIN.w,d2 ;Bytes pro Zeile
						move.b	#2,V_CUR_CT.w	;Z„hler auf 2 -> keinen Cursor zeichnen
						bclr		#CURSOR_STATE,RESERVED.w ;Cursor nicht sichtbar
						move.l	V_FNT_AD.w,d0	;Fontimageadresse

vt_char_col:		movem.l	d3-d4/a3,-(sp)
						lea		V_COL_BG.w,a2
						move.w	(a2)+,d3 		;V_COL_BG
						move.w	(a2)+,d2 		;V_COL_FG
						add.w 	d2,d2
						add.w 	d2,d2
						add.w 	d3,d3
						add.w 	d3,d3
						lea		palette_data(pc),a2
						move.l	0(a2,d2.w),d2	;Vordergrundfarbe
						move.l	0(a2,d3.w),d3	;Hintergrundfarbe
						btst		#INVERSE,RESERVED.w ;invertieren ?
						beq.s 	vt_char_col2
						exg		d2,d3
vt_char_col2:		movea.l	d0,a0
						adda.w	d1,a0
						movea.w	V_FNT_WD.w,a2
						movea.w	BYTES_LIN.w,a3
						lea		-32(a3),a3
						move.w	V_CEL_HT.w,d1
						subq.w	#1,d1 			;Zeilenz„hler

vt_char_cloop: 	move.b	(a0),d4
						moveq 	#7,d0

vt_char_cloop2:	add.b 	d4,d4
						bcc.s 	vt_char_cbg
						move.l	d2,(a1)+
						dbra		d0,vt_char_cloop2
						adda.w	a2,a0
						adda.w	a3,a1
						dbra		d1,vt_char_cloop

						movem.l	(sp)+,d3-d4/a3
						bra		vt_n_column

vt_char_cbg:		move.l	d3,(a1)+
						dbra		d0,vt_char_cloop2
						adda.w	a2,a0
						adda.w	a3,a1
						dbra		d1,vt_char_cloop

						movem.l	(sp)+,d3-d4/a3

vt_n_column:		move.w	V_CUR_XY0.w,d0
						cmp.w 	V_CEL_MX.w,d0	;letzte Spalte ?
						bge.s 	vt_l_column
						addi.l	#32,V_CUR_AD.w ;n„chste Spalte
						addq.w	#1,V_CUR_XY0.w
						moveq 	#-1,d0			;alles OK fr MiNT
						rts
vt_l_column:		btst		#WRAP,RESERVED.w ;Wrapping ein ?
						beq.s 	vt_con_exit
						addq.w	#1,V_HID_CNT.w	;Cursor sperren
vt_l_column2:		ext.l 	d0
						lsl.l 	#5,d0
						sub.l 	d0,V_CUR_AD.w	;Zeilenanfang (d0: High-Word=0 !)
						clr.w 	V_CUR_XY0.w
						move.w	V_CUR_XY1.w,d1
						pea		vt_con_exit2(pc)
						cmp.w 	V_CEL_MY.w,d1	;letzte Zeile (Scrolling) ?
						bge		scroll_up_page
						addq.l	#4,sp 			;Stack korrigieren
						move.l	v_cel_wr_LONG(pc),d0
						add.l 	d0,V_CUR_AD.w	;n„chste Textzeile
						addq.w	#1,V_CUR_XY1.w
vt_con_exit2:		subq.w	#1,V_HID_CNT.w	;Cursor zulassen
vt_con_exit:		rts

;;;;;;;;;;;;;;;;;;;;;;;
;ESC SEQUENZ abarbeiten
;;;;;;;;;;;;;;;;;;;;;;;
vt_esc_seq: 		cmpi.w	#89,d1			;ESC Y ?
						beq		vt_seq_Y
						move.w	d1,d2

						movem.w	V_CUR_XY0.w,d0-d1 ;Textspalte/-zeile
						movea.l	V_CUR_AD.w,a1	;Cursoradresse
						movea.w	BYTES_LIN.w,a2 ;Bytes pro Zeile
						move.l	#vt_con,con_state.w ;Sprungadresse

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
						move.l	a1,V_CUR_AD.w
						bra		cursor_on
;Cursor up and insert (VT52 ESC I)
vt_seq_I:			pea		cursor_on(pc)
						bsr		cursor_off
						subq.w	#1,d1 			;Cursor bereits in der obersten Zeile ?
						blt		scroll_down_page
						suba.l	v_cel_wr_LONG(pc),a1	;eine Zeile nach oben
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
						addq.w	#1,d1
						and.l		#$0000ffff,d1
						MC68020
						mulu.l	v_cel_wr_LONG(pc),d1
						MC68000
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
						move.w	V_CEL_MY.w,d5
						sub.w 	d1,d5 			;letzte Zeile ?
						beq.s 	vt_seq_L_exit

						movea.l	v_bas_ad.w,a0
						movea.l	a0,a1
						movea.w	BYTES_LIN.w,a2
						movea.w	a2,a3
						move.w	V_CEL_HT.w,d0
						mulu		d0,d1
						move.w	d1,d3
						add.w 	d0,d3
						move.w	V_CEL_MX.w,d4
						lsl.w 	#3,d4
						addq.w	#7,d4
						mulu		d0,d5
						subq.w	#1,d5
						moveq 	#3,d7
						moveq 	#0,d0
						moveq 	#0,d2
						jsr		bitblt_in
						movea.l	v_bas_ad.w,a1
						moveq		#0,d0
						move.w	V_CUR_XY1.w,d0
						MC68020
						mulu.l	v_cel_wr_LONG(pc),d0
						MC68000
						adda.l	d0,a1
						bra		clear_line2

vt_seq_L_exit: 	movea.l	V_CUR_AD.w,a1	;Startadresse
						bra		clear_line2 	;Zeile l”schen/ Register zurck

;Delete Line (VT52 ESC M)
vt_seq_M:			pea		cursor_on(pc)
						bsr		cursor_off
						bsr		set_x0			;Cursor an Zeilenanfang
						movem.l	d2-d7/a1-a6,-(sp) ;Register sichern
						move.w	V_CEL_MY.w,d7
						sub.w 	d1,d7 			;nur letzte Zeile l”schen ?
						beq.s 	vt_seq_M_last
						move.w	V_CEL_HT.w,d3
						moveq 	#0,d0
						mulu		d3,d1
						moveq 	#0,d2
						add.w 	d1,d3
						exg		d1,d3
						movem.w	V_CEL_MX.w,d4-d5
						addq.w	#1,d4
						lsl.w 	#4,d4
						subq.w	#1,d4
						mulu		V_CEL_HT.w,d5
						subq.w	#1,d5
						sub.w 	d1,d5
						bra		scroll_up2
vt_seq_M_last: 	bra		clear_line2

;Set cursor position (VT52 ESC Y)
vt_seq_Y:			move.l	#vt_set_y,con_state.w ;Sprungadresse
						rts
;y-Koordinate setzen
vt_set_y:			subi.w	#32,d1
						move.w	V_CUR_XY0.w,d0
						move.l	#vt_set_x,con_state.w ;Sprungadresse
						bra		set_cursor_xy
;x-Koordinate setzen
vt_set_x:			subi.w	#32,d1
						move.w	d1,d0
						move.w	V_CUR_XY1.w,d1
						move.l	#vt_con,con_state.w ;Sprungadresse
						bra		set_cursor_xy

;Foreground color (VT52 ESC b)
vt_seq_b:			move.l	#vt_set_b,con_state.w
						rts
vt_set_b:			lea		V_COL_FG.w,a1
vt_set_col: 		moveq 	#$0f,d0
						and.w 	d0,d1 			;ausmaskieren
						cmp.w 	d0,d1
						bne.s 	vt_write_col
						move.w	#$ff,d1
vt_write_col:		move.w	d1,(a1)
						move.l	#vt_con,con_state.w ;Sprungadresse
						rts
;Background color (VT52 ESC c)
vt_seq_c:			move.l	#vt_set_c,con_state.w
						rts
vt_set_c:			lea		V_COL_BG.w,a1
						bra.s 	vt_set_col
;Erase to start of page (VT52 ESC d)
vt_seq_d:			bsr.s 	vt_seq_o 		;ab Zeilenanfang l”schen
						move.w	V_CUR_XY1.w,d1 ;Textzeile
						beq.s 	vt_seq_d_exit
						movem.l	d2-d7/a1-a6,-(sp)
						mulu		V_CEL_HT.w,d1
						move.w	d1,d7
						subq.w	#1,d7 			;Zeilenz„hler

						movea.l	v_bas_ad.w,a1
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
						and.l		#$0000ffff,d1
						MC68020
						mulu.l	v_cel_wr_LONG(pc),d1
						MC68000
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
						moveq 	#0,d0 			;xs
						move.w	V_CEL_HT.w,d1	;ys
						moveq 	#0,d2 			;dx
						moveq 	#0,d3 			;yd
						movem.w	V_CEL_MX.w,d4-d5
						addq.w	#1,d4
						lsl.w 	#3,d4
						subq.w	#1,d4 			;dx
						mulu		V_CEL_HT.w,d5
						subq.w	#1,d5 			;dy
scroll_up2: 		moveq 	#3,d7 			;Modus fr bitblt
						movea.l	v_bas_ad.w,a0
						movea.l	a0,a1
						movea.w	BYTES_LIN.w,a2
						movea.w	a2,a3
						jsr		bitblt_in
						movea.l	v_bas_ad.w,a1
						moveq		#0,d0
						move.w	V_CEL_MY.w,d0
						MC68020
						mulu.l	v_cel_wr_LONG(pc),d0
						MC68000
						adda.l	d0,a1
						bra.s 	clear_line2

scroll_down_page: movem.l	d2-d7/a1-a6,-(sp)
						moveq 	#0,d0 			;xs
						moveq 	#0,d1 			;ys
						moveq 	#0,d2 			;xd
						move.w	V_CEL_HT.w,d3	;yd
						movem.w	V_CEL_MX.w,d4-d5
						addq.w	#1,d4
						addq.w	#1,d5
						lsl.w 	#3,d4
						subq.w	#1,d4 			;dx
						mulu		d3,d5
						subq.w	#1,d5 			;dy
						moveq 	#3,d7 			;Modus fr bitblt
						movea.l	v_bas_ad.w,a0
						movea.l	a0,a1
						movea.w	BYTES_LIN.w,a2
						movea.w	a2,a3
						jsr		bitblt_in
						movea.l	v_bas_ad.w,a1
						bra.s 	clear_line2

clear_line: 		movem.l	d2-d7/a1-a6,-(sp)


;Eingabe
;a1.l
clear_line2:		move.w	V_CEL_HT.w,d7
						subq.w	#1,d7
;d7.w Zeilenz„hler
clear_lines:		move.w	V_COL_BG.w,d6	;Hintergrundfarbe
						beq.s 	clear_lwhite	;weiž?

						add.w 	d6,d6
						add.w 	d6,d6
						lea		palette_data(pc),a2
						adda.w	d6,a2
						move.l	(a2),d6			;Hintergrundfarbe

						move.w	V_CEL_MX.w,d4

						move.w	BYTES_LIN.w,d5
						move.w	d4,d2
						addq.w	#1,d2 			;Zeichenanzahl pro Zeile
						lsl.w 	#5,d2 			;32 Bytes pro Zeichen
						sub.w 	d2,d5 			;Abstand zur n„chsten Zeile

clear_line_bloop: move.w	d4,d2
clear_line_loop:	REPT 8
						move.l	d6,(a1)+
						ENDM
						dbra		d2,clear_line_loop
						adda.w	d5,a1
						dbra		d7,clear_line_bloop

						movem.l	(sp)+,d2-d7/a1-a6
						rts

clear_lwhite:		moveq 	#$ffffffff,d6

						move.w	V_CEL_MX.w,d4
						move.w	d4,d2

						addq.w	#1,d2 			;Zeichenanzahl pro Zeile
						lsl.w 	#5,d2 			;32 Bytes pro Zeichen
						move.w	BYTES_LIN.w,d5
						sub.w 	d2,d5

clear_lw_bloop:	move.w	d4,d2
clear_lw_loop: 	REPT 8
						move.l	d6,(a1)+
						ENDM
						dbra		d2,clear_lw_loop
						adda.w	d5,a1
						dbra		d7,clear_lw_bloop

						movem.l	(sp)+,d2-d7/a1-a6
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
						bra		clear_lines

;Bereich einer Textzeile l”schen
;Eingaben
;d2.w Spaltenanzahl -1
;a1.l Adresse
;a2.w Bytes pro Zeile
;Ausgaben
;d0-d2/a0-a1 werden zerst”rt
clear_line_part:	move.l	d3,-(sp)
						move.w	V_COL_BG.w,d3	;Hintergrundfarbe
						add.w 	d3,d3
						add.w 	d3,d3
						lea		palette_data(pc),a0
						move.l	0(a0,d3.w),d3	;Hintergrundfarbe

						move.w	V_CEL_HT.w,d1
						subq.w	#1,d1 			;Zeilenz„hler

						move.w	d2,d0
						addq.w	#1,d0
						lsl.w 	#5,d0
						movea.w	BYTES_LIN.w,a0
						suba.w	d0,a0

clear_lpart_bloop:move.w	d2,d0
clear_lpart_loop: REPT 8
						move.l	d3,(a1)+
						ENDM
						dbra		d0,clear_lpart_loop
						adda.w	a0,a1
						dbra		d1,clear_lpart_bloop

						move.l	(sp)+,d3
						rts


;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						;7. Escapes'

; ESCAPE (VDI 5)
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
						move.l	#vt_con,con_state.w ;Zeiger auf VT-Routine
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
						subq.w	#1,d3 			;zu wenige Zeichen ?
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
