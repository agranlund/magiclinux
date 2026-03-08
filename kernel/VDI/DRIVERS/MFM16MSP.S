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
						lea		-64(a3),a3
						addq.l	#2,a2 			;Adresse des Hintergrunds
undraw_spr_loop:	REPT 16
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

						moveq 	#0,d6
						moveq 	#0,d7
						move.b	7(a0),d6 		;Hintergrundfarbe
						move.b	9(a0),d7 		;Vordergrundfarbe
						lea		color_remap,a1
						move.b	0(a1,d6.w),d6
						move.b	0(a1,d7.w),d7
						add.w 	d6,d6
						add.w 	d6,d6
						add.w 	d7,d7
						add.w 	d7,d7
						movea.l	aes_wk_ptr,a1
						lea		c_palette(a1),a1
						move.l	0(a1,d6.w),d6
						move.l	0(a1,d7.w),d7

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

						movea.l	a1,a4
						move.w	d0,d4
						cmp.w 	#15,d2			;volle Breite?
						beq.s 	draw_spr_saddr
						moveq 	#0,d4
						tst.w 	d0 				;Åberschreitet den linken Rand?
						bmi.s 	draw_spr_saddr
						moveq 	#-15,d4
						add.w 	DEV_TAB0.w,d4	;32 Bytes vom rechten Rand entfernt

draw_spr_saddr:	add.w 	d4,d4
						add.w 	d4,d4
						adda.w	d4,a4

						move.l	a4,(a2)+ 		;Adresse des Hintergrunds
						move.w	#$0100,(a2)+	;Bereich gesichert
						movea.w	BYTES_LIN.w,a3
						lea		-64(a3),a3		;Abstand zur nÑchsten Zeile
						move.w	d3,d5

draw_spr_sloop:	REPT 16
						move.l	(a4)+,(a2)+
						ENDM

						adda.w	a3,a4

						dbra		d5,draw_spr_sloop

						movea.w	BYTES_LIN.w,a3
						add.w 	d2,d2
						add.w 	d2,d2
						suba.w	d2,a3
						subq.w	#4,a3
						asr.w 	#2,d2

						add.w 	d0,d0
						add.w 	d0,d0
						adda.w	d0,a1
						asr.w 	#2,d0
						cmp.w 	#15,d2			;Mauszeiger an einem der RÑnder?
						beq.s 	draw_it

						tst.w 	d0 				;Mauszeiger am linken Rand?
						bpl.s 	draw_it

						add.w 	d0,d0
						add.w 	d0,d0
						suba.w	d0,a1
						asr.w 	#2,d0
						neg.w 	d0
						bra.s 	draw_spr_bloop

draw_it: 			moveq 	#0,d0

draw_spr_bloop:	move.w	(a0)+,d4 		;Hintergrundmaske
						move.w	(a0)+,d5 		;Vordergrundmaske
						lsl.w 	d0,d4 			;shiften, falls Mauszeiger am linken Rand
						lsl.w 	d0,d5
						move.w	d2,d1 			;BreitenzÑhler

draw_spr_loop: 	add.w 	d5,d5 			;Vordergrundbit gesetzt?
						bcc.s 	draw_spr_bg
						move.l	d7,(a1)+
						add.w 	d4,d4
						dbra		d1,draw_spr_loop
						bra.s 	draw_spr_next

draw_spr_bg:		add.w 	d4,d4
						bcc.s 	draw_spr_nth
						move.l	d6,(a1)+
						dbra		d1,draw_spr_loop
						bra.s 	draw_spr_next

draw_spr_nth:		addq.l	#4,a1
						dbra		d1,draw_spr_loop

draw_spr_next: 	adda.w	a3,a1 			;nÑchste Zeile
						dbra		d3,draw_spr_bloop

draw_spr_exit: 	rts
