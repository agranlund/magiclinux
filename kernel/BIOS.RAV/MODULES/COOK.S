**********************************************************************
*
* Installation der Cookies (Raven)
*
* Installiert werden:
*
*    _CPU
*    _FPU
*    _VDO
*    _MCH
*    _SND
*    MagX
*

install_cookies:
 move.l   a5,-(sp)
 lea      cookies,a5               ; Adresse der Cookies
 move.l   sp,a2                    ; Stackpointer retten
 move.l   a5,_p_cookies            ; Pointer setzen
* _CPU Cookie, Loword enthÑlt den <cpu_typ>
 move.l   #'_CPU',(a5)+
 clr.w    (a5)+
 move.w   cpu_typ,(a5)+

* FPU bestimmen

* Nach Atari Dokumentation ist die Belegung wie folgt:
* _FPU Cookie ist IMMER da !!!
* Belegung im Highword:
*  0 = keine Hardware- FPU
*  1 = Atari Register FPU (memory mapped)
*  2 = LineF FPU
*  3 = Atari Register FPU + LineF FPU
*  4 = mit Sicherheit 68881 LineF FPU
*  5 = Atari Register FPU + mit Sicherheit 68881 LineF FPU
*  6 = mit Sicherheit 68882 LineF FPU
*  7 = Atari Register FPU + mit Sicherheit 68882 LineF FPU
*  8 = 68040 internal LineF FPU
*  9 = Atari Register FPU + 68040 internal LineF FPU
* Das Loword ist fÅr eine spÑtere eventuelle
* softwaremÑûige LineF- Emulation reserviert und derzeit immer 0

 moveq    #0,d1
* Test auf (Line F) FPU
 movea.l  $2c,a1                   ; LineF retten
 move.l   #_nolfpu,$2c             ; bei LineF Trap gehts dahin
;move.l   #_nolfpu,$34             ; TOS 2.05
 fsave    -(sp)                    ; und noch testen, was fÅr eine FPU
 move.w   (sp),d0                  ; Version Bytes ($18=881,$38=882,$40=68040)
 cmp.b    #$18,d0                  ; 68881 ?
 beq.b    _is881
 cmp.b    #$38,d0                  ; 68882 ?
 beq.b    _is882
 cmp.b    #$40,d0                  ; 68040 internal FPU ?
 bne.b    _no040
 addq.w   #2,d1                    ; 8: 68040
_is882:
 addq.w   #2,d1                    ; 6: 68882
_is881:
 addq.w   #2,d1                    ; 4: 68881
_no040:
 addq.w   #2,d1                    ; 2: LineF- FPU
 st.b     is_fpu
_nolfpu:                           ; keine LineF FPU
 swap     d1                       ; Kennung ins Hiword
 move.l   a1,$2c                   ; alten LineF restaurieren
 move.l   a2,sp                    ; Stack wiederherstellen
 move.l   #'_FPU',(a5)+
 move.l   d1,(a5)+                 ; und FPUs eintragen

* _VDO Cookie eintragen
 move.l   #'_VDO',(a5)+
 move.l   #-1,(a5)+                ; keine Atari-Videohardware

* _MCH Cookie: Raven
 clr.b    machine_type             ; MagiC-intern: ST
 move.l   #'_MCH',(a5)+
 move.l   #$00070000,(a5)+

* _SND Cookie: nur PSG
 move.l   #'_SND',(a5)+
 move.l   #1,(a5)+
 sf.b     hd_flag                  ; keine HD-UnterstÅtzung

* _IDT-Cookie

 move.l   #'_IDT',(a5)+
     IF   COUNTRY=FRG
 move.l   #$112e,(a5)+             ; 24h/DMY/'.'
     ENDIF
     IF   COUNTRY=USA
 move.l   #$002f,(a5)+             ; 12h/MDY/'/'
     ENDIF
     IF   COUNTRY=UK
 move.l   #$112d,(a5)+             ; 24h/DMY/'-'
     ENDIF
     IF   COUNTRY=FRA
 move.l   #$112f,(a5)+             ; 24h/DMY/'/'
     ENDIF

* MagiX- Cookie
 move.l   #'MagX',(a5)+
 move.l   #config_status,(a5)+

* Endmarkierung
 clr.l    (a5)+
 move.l   #NCOOKIES,(a5)           ; Platz fÅr insgesamt 20+1 Cookies
 move.l   (sp)+,a5
 rts
