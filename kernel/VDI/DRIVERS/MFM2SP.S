;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'LineA'


;Undraw Sprite ($A00C)
;Eingaben
;a2.l Zeiger auf den Sprite-Save-Block
;Ausgaben
;d2/a1-a5 werden zerstîrt
undraw_sprite:		move.w	(a2)+,d2
						subq.w	#1,d2 			;Sprite-Zeilen - 1 wg. dbf
						bmi.s 	undraw_exit

						movea.l	(a2)+,a1 		;Zieladresse
						bclr		#0,(a2)			;Bereich gesichert ?
						beq.s 	undraw_exit
						movea.w	BYTES_LIN.w,a3
						addq.l	#2,a2 			;Adresse des Hintergrunds
undraw_1_plane:	move.l	(a2)+,(a1)
						adda.w	a3,a1 			;nÑchste Zeile
						dbra		d2,undraw_1_plane
undraw_exit:		rts

;Draw Sprite ($A00D)
;Eingaben
;d0.w x
;d1.w y
;a0.l Zeiger auf die Spritedefinition
;a2.l Zeiger auf den Hintergrundbuffer
;Ausgaben
;d0-d7/a0-a5 werden zerstîrt
draw_sprite:		move.l	a6,-(sp)
						move.w	6(a0),-(sp) 	;Hintergrundfarbe
						move.w	8(a0),-(sp) 	;Vordergrundfarbe
						clr.w 	d2
						tst.w 	4(a0) 			;intform
						bge.s 	vdi_form 		;+1-> VDI-Format
						moveq 	#16,d2			;-1-> XOR-Format

vdi_form:			move.w	d2,-(sp) 		;Offset fÅr VDI/XOR-Routinen
						clr.w 	d2 				;Offset fÅr MOVE-Routinen
						sub.w 	(a0),d0			;X_Koord - intxhot
						bcs.s 	Xko_lt_intxh	;X_Koord < intxhot

						move.w	x_res(pc),d3	;WORK_OUT[0] max. Rasterbreite
						subi.w	#15,d3
						cmp.w 	d3,d0
						bhi.s 	X_am_rRand		;X_koord > Rasterbreite-15
						bra.s 	get_yhot

Xko_lt_intxh:		addi.w	#16,d0			;X_koord+16
						moveq 	#4,d2 			;Offset fÅr MOVE-Routinen
						bra.s 	get_yhot

X_am_rRand: 		moveq 	#8,d2
get_yhot:			sub.w 	2(a0),d1 		;Y_Koord - intyhot
						lea		10(a0),a0		;Zeiger auf das Sprite-Image
						bcs.s 	Y_am_oRand		;Y_koord < intyhot

						move.w	y_res(pc),d3	;max. Rasterhîhe
						subi.w	#15,d3			;Rasterhîhe - 15
						cmp.w 	d3,d1

						bhi.s 	Y_am_uRand		;Y_Koord > Rasterhîhe-15
						moveq 	#16,d5
						bra.s 	hole_Koord

Y_am_oRand: 		move.w	d1,d5
						addi.w	#16,d5
						asl.w 	#2,d1
						suba.w	d1,a0
						clr.w 	d1
						bra.s 	hole_Koord

Y_am_uRand: 		move.w	y_res(pc),d5	;max. Rasterhîhe
						sub.w 	d1,d5
						addq.w	#1,d5

hole_Koord: 		bsr		calc_addr
						andi.w	#15,d0

						lea		draw_sprite_right(pc),a3
						move.w	d0,d6 			;Xbit sichern
						cmpi.w	#8,d6
						bcs.s 	load_drrout 	;Xbit < 8

;mindestens 8 ROR-> daher Åber ROL gehen
						lea		draw_sprite_left(pc),a3
						move.w	#16,d6
						sub.w 	d0,d6 			;16 - ROR-Anzahl

load_drrout:		movea.l	draw_spr_tab1(pc,d2.w),a5
						movea.l	draw_spr_tab2(pc,d2.w),a6

						move.w	PLANES.w,d7
						move.w	d7,d3
						add.w 	d3,d3 			;PLANES*2
						ext.l 	d3
						move.w	BYTES_LIN.w,d4 ;Bytes pro Pixelzeile

						move.w	d5,(a2)+ 		;Zeilenanzahl
						move.l	a1,(a2)+ 		;Quelladresse
						cmpa.l	#draw_spr_word2,a6
						bne.s 	draw_x_ok
						sub.l 	d3,-4(a2)
draw_x_ok:			move.w	#$0300,(a2)+	;Information in Langworten
						subq.w	#1,d5
						bpl.s 	draw_spr_next	;VerknÅpfungsmode wÑhlen
						bra.s 	draw_spr_exit

draw_spr_tab1: 	DC.L draw_spr_long
						DC.L draw_spr_left
						DC.L draw_spr_right
draw_spr_tab2: 	DC.L draw_spr
						DC.L draw_spr_word1
						DC.L draw_spr_word2

draw_spr_loop: 	clr.w 	d0
						lsr.w 	2(sp) 			;Vordergrundfarbe
						addx.w	d0,d0
						lsr.w 	4(sp) 			;Hintergrundfarbe
						roxl.w	#3,d0
						add.w 	(sp),d0			;Offset fÅr VDI/XOR-Rout. addieren
						movea.l	draw_spr_link(pc,d0.w),a4 ;Sprungadresse

						move.w	d5,-(sp)
						movem.l	a0-a2,-(sp)
						jsr		(a6)				;Bildebene ausgeben
						movem.l	(sp)+,a0-a2
						move.w	(sp)+,d5

						addq.l	#2,a1 			;nÑchste Bildebene
						addq.l	#2,a2 			;nÑchste Bufferebene

draw_spr_next: 	dbra		d7,draw_spr_loop
draw_spr_exit: 	addq.l	#6,sp
						movea.l	(sp)+,a6
						rts
; Adressen der VerknÅpfungsroutinen
draw_spr_link: 	DC.L draw_spr_vdi0
						DC.L draw_spr_vdi1
						DC.L draw_spr_vdi2
						DC.L draw_spr_vdi3
						DC.L draw_spr_eor0
						DC.L draw_spr_eor1
						DC.L draw_spr_eor2
						DC.L draw_spr_eor3

;Hauptschleife, um eine Bildebenen auszugeben
;Eingaben
;d3.w Abstand zum nÑchsten Wort der Bildebene
;a1.l Zieladresse
;a2.l Sprite-Save-Buffer
;a3.l Adresse der Rotierroutine

;Ausgaben
;d2.l Hintergrund
draw_spr:			move.w	(a1),d2
						move.w	d2,(a2)
						adda.w	d3,a2
						swap		d2
						move.w	0(a1,d3.w),d2
						move.w	d2,(a2)
						adda.w	d3,a2
						jmp		(a3)
draw_spr_long: 	move.w	d2,0(a1,d3.w)
						swap		d2
						move.w	d2,(a1)
						adda.w	d4,a1 			;nÑchste Zeile
						dbra		d5,draw_spr
						rts

draw_spr_word1:	move.w	(a1),d2
						move.w	d2,(a2)
						adda.w	d3,a2
						move.w	0(a1,d3.w),(a2)
						adda.w	d3,a2
						jmp		(a3)
draw_spr_left: 	move.w	d2,(a1)
						adda.w	d4,a1 			;nÑchste Zeile
						dbra		d5,draw_spr_word1
						rts

draw_spr_word2:	move.w	(a1),d2
						neg.w 	d3
						move.w	0(a1,d3.w),(a2)
						neg.w 	d3
						adda.w	d3,a2
						move.w	d2,(a2)
						adda.w	d3,a2
						swap		d2
						jmp		(a3)
draw_spr_right:	swap		d2
						move.w	d2,(a1)
						adda.w	d4,a1 			;nÑchste Zeile
						dbra		d5,draw_spr_word2
						rts

;Spritezeile auslesen und rotieren
;Eingaben
;d6.l Shiftanzahl

;a0.l Zeiger auf Vorder- und Hintergrundmaske
;a4.l Adresse der VerknÅpfenden Routine
;Ausgaben
;d0.l Vordergrundmaske
;d1.l Hintergrundmaske
draw_sprite_left: moveq 	#0,d0
						moveq 	#0,d1
						move.w	(a0)+,d0 		;Sprite
						move.w	(a0)+,d1 		;Maske
						rol.l 	d6,d0 			;um Xbit rotieren
						rol.l 	d6,d1 			;um Xbit rotieren
						jmp		(a4)				;je nach VerknÅpfung LINK-Rout. anspringen

draw_sprite_right:move.l	(a0)+,d0 		;Sprite/Maske
						move.w	d0,d1
						swap		d1
						clr.w 	d0 				;Sprite
						clr.w 	d1 				;Maske
						ror.l 	d6,d0 			;um Xbit rotieren
						ror.l 	d6,d1 			;um Xbit rotieren
						jmp		(a4)				;je nach VerknÅpfung LINK-Rout. anspringen

;VerknÅpfungsroutinen
;Eingaben
;d0.l Vordergrundmaske
;d1.l Hintergrundmaske
;d2.l Bildausschnitt
;a5.l Adresse der ausgebenden Routine
;Ausgaben
;d2.l Ausgabezeile
draw_spr_vdi0: 	or.l		d1,d0
						not.l 	d0
						and.l 	d0,d2
						jmp		(a5)
draw_spr_vdi1: 	or.l		d0,d2
						not.l 	d1
						and.l 	d1,d2
						jmp		(a5)
draw_spr_vdi2: 	not.l 	d0
						and.l 	d0,d2
						or.l		d1,d2
						jmp		(a5)
draw_spr_vdi3: 	or.l		d0,d2
						or.l		d1,d2
						jmp		(a5)
draw_spr_eor0: 	eor.l 	d1,d2
						not.l 	d0
						and.l 	d0,d2
						jmp		(a5)
draw_spr_eor1: 	or.l		d0,d2
						eor.l 	d1,d2
						jmp		(a5)
draw_spr_eor2: 	not.l 	d0
						and.l 	d0,d2
						eor.l 	d1,d2
						jmp		(a5)
draw_spr_eor3: 	eor.l 	d0,d2
						or.l		d1,d2
						jmp		(a5)

;Adresse auflîsungsunabhÑngig berechnen
;Eingaben
;d0.w x
;d1.w y
;Ausgaben
;d0.w x
;d1.w y
;a1.l Adresse
calc_addr:			move.w	d0,-(sp)
						move.w	d1,-(sp)

						movea.l	v_bas_ad.w,a1
						muls		BYTES_LIN.w,d1
						adda.l	d1,a1 			;Zeilenadresse
						and.w 	#$fff0,d0
						asr.w 	#3,d0 			;Anzahl der Bytes
						adda.w	d0,a1 			;Zieladresse
						move.w	(sp)+,d1
						move.w	(sp)+,d0
						rts
