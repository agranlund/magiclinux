;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
						; 'LineA'

;Undraw Sprite ($A00C)
;Eingaben
;a2.l Zeiger auf den Sprite-Save-Block
;Ausgaben
;d2/a1-a5 werden zerstîrt
undraw_sprite: 	move.w	(a2)+,d2
						subq.w	#1,d2 			;Sprite-Zeilen - 1 wg. dbf
						bmi.s 	undraw_exit
						movea.l	(a2)+,a1 		;Zieladresse
						bclr		#0,(a2)			;Bereich gesichert ?
						beq.s 	undraw_exit

						movea.w	BYTES_LIN.w,a3
						lea		-12(a3),a3
						addq.l	#2,a2 			;Adresse des Hintergrunds
undraw_spr_loop:	REPT 3
						move.l	(a2)+,(a1)+
						ENDM
						adda.w	a3,a1
						dbra		d2,undraw_spr_loop

undraw_exit:		rts

;Draw Sprite ($A00D)
;Eingaben
;d0.w x
;d1.w y
;a0.l Zeiger auf die Spritedefinition
;a2.l Zeiger auf den Hintergrundbuffer
;Ausgaben
;d0-d7/a0-a5 werden zerstîrt
draw_sprite:		moveq 	#15,d2			;Breite - 1
						moveq 	#15,d3			;Hîhe - 1

						move.b	7(a0),d6 		;Hintergrundfarbe
						move.b	9(a0),d7 		;Vordergrundfarbe
						and.w		#15,d6
						and.w		#15,d7

						sub.w 	(a0)+,d0 		;X_Koord - intxhot
						bpl.s 	draw_spr_x2

						add.w 	d0,d2 			;zu zeichnende Breite - 1
						bmi		draw_spr_exit

draw_spr_x2:		move.w	DEV_TAB0.w,d4	;WORK_OUT[0] max. Rasterbreite
						subi.w	#15,d4
						sub.w 	d0,d4
						bge.s 	draw_spr_y

						add.w 	d4,d2 			;zu zeichnende Breite - 1
						bmi		draw_spr_exit

draw_spr_y: 		sub.w 	(a0)+,d1 		;Y_Koord - intyhot
						addq.l	#6,a0 			;Zeiger auf das Sprite-Image
						bpl.s 	draw_spr_y2

						add.w 	d1,d3 			;zu zeichnende Hîhe - 1
						bmi		draw_spr_exit
						add.w 	d1,d1
						add.w 	d1,d1
						suba.w	d1,a0 			;Sprite-Start korrigieren
						moveq 	#0,d1

draw_spr_y2:		move.w	DEV_TAB1.w,d5	;WORK_OUT[0] max. Rasterbreite
						subi.w	#15,d5
						sub.w 	d1,d5
						bge.s 	draw_spr_save

						add.w 	d5,d3 			;zu zeichnende Hîhe - 1
						bmi		draw_spr_exit

draw_spr_save: 	move.w	d3,(a2)
						addq.w	#1,(a2)+ 		;gespeicherte Zeilenanzahl

						muls		BYTES_LIN.w,d1
						movea.l	v_bas_ad.w,a1
						adda.l	d1,a1 			;Zeilenadresse

						moveq 	#0,d4
						tst.w 	d0 				;Åberschreitet den linken Rand?
						bmi.s 	draw_spr_saddr
						moveq 	#-19,d4
						add.w 	DEV_TAB0.w,d4	;20 Bytes vom rechten Rand entfernt
						cmp.w 	d0,d4
						blt.s 	draw_spr_saddr
						moveq 	#$fffffffc,d4
						and.w 	d0,d4
draw_spr_saddr:	movea.l	a1,a4 			;Zeilenadresse
						lsr.w 	#1,d4
						adda.w	d4,a4 			;+ Langwortposition

						move.l	a4,(a2)+ 		;Adresse des Hintergrunds
						move.w	#$0100,(a2)+	;Bereich gesichert
						movea.w	BYTES_LIN.w,a3
						lea		-12(a3),a3		;Abstand zur nÑchsten Zeile
						move.w	d3,d5

draw_spr_sloop:	REPT 3
						move.l	(a4)+,(a2)+
						ENDM
						adda.w	a3,a4
						dbra		d5,draw_spr_sloop

						movea.w	BYTES_LIN.w,a3
						moveq 	#1,d1
						and.w 	d0,d1
						beq.s 	draw_high
						moveq 	#$fffffff0,d1
						bra.s 	draw_s

draw_high:			moveq 	#$0f,d1
						lsl.w 	#4,d6
						lsl.w 	#4,d7

draw_s:				asr.w 	#1,d0
						adda.w	d0,a1
						cmp.w 	#15,d2
						beq.s 	draw_it

						tst.w 	d0
						bpl.s 	draw_it
						suba.w	d0,a1
						neg.w 	d0
						bra.s 	draw_spr_bloop

draw_it: 			moveq 	#0,d0

draw_spr_bloop:	move.w	(a0)+,d4 		;Hintergrundmaske
						move.w	(a0)+,d5 		;Vordergrundmaske
						lsl.w 	d0,d4 			;shiften, falls Mauszeiger am linken Rand
						lsl.w 	d0,d5

						move.l	a1,-(sp)
						movem.w	d1-d2/d6-d7,-(sp)
draw_spr_loop: 	add.w 	d5,d5 			;Vordergrundbit gesetzt?
						bcc.s 	draw_spr_bg
						and.b 	d1,(a1)
						or.b		d7,(a1)
						add.w 	d4,d4
						bra.s 	draw_spr_nth

draw_spr_bg:		add.w 	d4,d4
						bcc.s 	draw_spr_nth
						and.b 	d1,(a1)
						or.b		d6,(a1)

draw_spr_nth:		ror.b 	#4,d1
						ror.b 	#4,d6
						ror.b 	#4,d7
						cmp.b 	#$0f,d1
						bne.s 	draw_sprna
						addq.l	#1,a1
draw_sprna: 		dbra		d2,draw_spr_loop

						movem.w	(sp)+,d1-d2/d6-d7
						movea.l	(sp)+,a1
						adda.w	a3,a1 			;nÑchste Zeile
						dbra		d3,draw_spr_bloop

draw_spr_exit: 	rts
