/*
 * Copyright (C) 1990-2026 Andreas Kromke, andreas.kromke@gmail.com
 *
 * This program is free software; you can redistribute it or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 3
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

/*
*
* Host functions to accelerate VDI
*
*/

#include <stdlib.h>
#include <sys/param.h>
#include "config.h"
#include "emulation_globals.h"
#include "Debug.h"
#include "register_model.h"
#include "mem_access_68k.h"
#include "Globals.h"
#include "HostVDI.h"

#if !defined(_DEBUG_VDI)
 #undef DebugInfo
 #define DebugInfo(...)
 #undef DebugInfo2
 #define DebugInfo2(...)
#endif



/*
;unverändert müssen die folgenden Adressen bleiben:
;device_id	10
;wr_mode		60
;colors		20
;l_color		70
;l_sdstyle	94
;t_color		100
;f_color		190
;f_style		194
;f_interior	192
;f_pointer	198

;Workstation-Attributtabelle
;;;;;;;;;;;;;;;;;;;;;;;;;;;;

WK_LENGTH			EQU	600					;Länge der WK ohne Füllmuster

;Informationen für die Treiberverwaltung
disp_addr1			EQU	0 						;Zeiger auf NVDI-Dispatcher
disp_addr2			EQU	4 						;Zeiger auf Treiber-Dispatcher
wk_handle			EQU	8 						;Handle des Treibers

;Koordinatensystem
driver_id			EQU	10						;.w Geräte-ID
pixel_width 		EQU	12						;.w Breite eines Pixels in Mikrometern
pixel_height		EQU	14						;.w Höhe eines Pixels in Mikrometern
res_x 				EQU	16						;.w Rasterbreite -1
res_y 				EQU	18						;.w Rasterhöhe -1
colors				EQU	20						;.w Anzahl der Farbstifte -1
res_ratio			EQU	22						;.w Seitenverhältnis <0: vertikal stauchen ; >0 vertikal dehnen

driver_type			EQU	24						;.b Treibertyp (NVDI oder GDOS)
driver_device		EQU	26						;.w Gerät (Bildschirm-, Drucker-, Metafile oder z.B. Memory-Treiber)
;Treibertyp (GDOS oder NVDI) im höchsten Bit von driver_device kodieren

;Treiberspezifische Daten

input_mode			EQU	30					;.b Modi der Eingabegeräte

;Notlösungen:
;Der Allzweckbuffer, Notlösung!
buffer_addr 		EQU	32						;.l Zeiger auf den Buffer
buffer_len			EQU	36						;.l Länge des Buffers in Bytes
bez_buffer			EQU	40						;.l Bezier-Buffer von v_set_app_buf
bez_buf_len 		EQU	44						;.l Länge des Bezier-Buffers

;Arrays für Eingabekoordinaten
gdos_buffer 		EQU	48						;.l Buffer für GDOS-Treiber

;Begrenzung der Grafikkommandos
clip_xmin			EQU	52						;Minimum - x
clip_ymin			EQU	54						;Minimum - y
clip_xmax			EQU	56						;Maximum - x
clip_ymax			EQU	58						;Maximum - y

;Logische Verknüpfung der Grafikkommandos
wr_mode				EQU	60						;Grafikmodus

bez_on				EQU	62							;.w 0: Beziers aus 1: Beziers an
bez_qual 			EQU	64							;.w Bezierqualität von 0-5

;Liniendarstellung
l_color				EQU	70							;.w Linienfarbe
l_width				EQU	72							;.w Linienbreite
l_start				EQU	74							;.w Linienanfang
l_end 				EQU	76							;.w Linienende
l_lastpix			EQU	78							;.w -1 = letzten Punkt nicht setzen, otherwise zero
l_style				EQU	80							;.w Linienstil
l_styles 			EQU	82							;.w Linienmuster[6]
l_sdstyle			EQU	94							;.w selbstdefinierter Linienstil

;Textdarstellung
t_color				EQU	100						;.w Textfarbe

t_mapping			EQU	105						;.b 0: direkt mit Index indizieren 1: t_asc_map benutzen
t_first_ade 		EQU	106						;.w Nummer des ersten Zeichens
t_ades				EQU	108						;.w Anzahl der Zeichen -1
t_space_index		EQU	110						;.w Index des Leerzeichens (Trennzeichen bei v_justified)
t_unknown_index	EQU	112						;.w Index für ein nicht bekanntes Zeichen (wird bei falschem Index ausgegeben)
t_prop				EQU	114						;.b 1: Font ist proportional
t_grow				EQU	115						;.b -1: vergrößern +1: verkleinern (nur Bitmap-Fonts)
t_no_kern			EQU	116						;.w Anzahl der Kerning-Paare (0: keine Kerning-Paare vorhanden; < 0: Kerning ausgeschaltet)
t_no_track			EQU	118						;.w Anzahl der Track-Kerning-Paare

t_hor 				EQU	120						;.w horizontale Ausrichtung
t_ver 				EQU	122						;.w vertikale Ausrichtung

t_base				EQU	124						;.w Oberkante<->Basislinie
t_half				EQU	126						;.w Oberkante<->Halblinie
t_descent			EQU	128						;.w Oberkante<->Buchstabenoberkante
t_bottom 			EQU	130						;.w Oberkante<->Unterkante
t_ascent 			EQU	132						;.w Oberkante<->Buchstabenunterkante
t_top 				EQU	134						;.w Oberkante<->Oberkante

t_left_off			EQU	140						;.w linker Offset bei Kursivschrift
t_whole_off 		EQU	142						;.w Verbreiterung bei Kursivschrift
t_thicken			EQU	144						;.w Verbreiterung bei Fettschrift
t_uline				EQU	146						;.w Dicke der Unterstreichung
t_ulpos				EQU	148						;.w Abstand der Unterstreichung von der Zeichenzellenoberkante

t_width				EQU	150						;.w Textbreite
t_height 			EQU	152						;.w Texthöhe
t_cwidth 			EQU	154						;.w Zellenbreite
t_cheight			EQU	156						;.w Zellenhöhe
t_point_last		EQU	158						;.w letzte eingestellte Punkthöhe oder 0, wenn vst_height() benutzt wurde

t_scale_width		EQU	160						;.l Breite in 1/65536 Pixeln (relativ) für die Zeichengenerierung
t_scale_height		EQU	164						;.l Höhe in 1/65536 Pixeln für die Zeichengenerierung
t_rotation			EQU	168						;.w Textrotation
t_skew				EQU	170						;.w Neigung gegen den Uhrzeigersinn in 1/10 Grad
t_effects			EQU	172						;.w Texteffekte
t_light_pct			EQU	174						;.w Prozentangabe für das Grauraster
t_light_fill		EQU	176						;.l Zeiger auf ein Grauraster für helle Schrift

;Musterdarstellung
f_color				EQU	190						;.w Füllfarbe
f_interior			EQU	192						;.w Fülltyp
f_style				EQU	194						;.w Musterindex
f_perimeter 		EQU	196						;.w Flag für Umrahmung
f_pointer			EQU	198						;.l Zeiger aufs aktuelle Füllmuster
f_planes 			EQU	202						;.w Planeanzahl des eingestellten Musters - 1
f_fill0				EQU	204						;.l Zeiger auf ein weißes Füllmuster
f_fill1				EQU	208						;.l Zeiger auf ein vollflächiges Füllmuster
f_fill2				EQU	212						;.l Zeiger auf Graumuster (das erste Muster mit Index 0 ist nicht einstellbar!)
f_fill3				EQU	216						;.l Zeiger auf Schraffuren (das erste Muster mit Index 0 ist nicht einstellbar!)
f_spointer			EQU	220						;.l Zeiger aufs selbstdefinierte Füllmuster
f_splanes 			EQU	224						;.w Planeanzahl des selbstdefinierten Musters
f_saddr				EQU	WK_LENGTH				;Hier wird das USER-DEF gespeichert

;Markerdarstellung
m_color           EQU	230						;.w Markerfarbe
m_type            EQU	232						;.w Markertyp
m_width           EQU	234						;.w Markerbreite
m_height          EQU	236						;.w Markerhöhe
m_data            EQU	238						;.l Zeiger auf die Markerdaten

t_number 			EQU	250						;.w Zeichensatznummer
t_font_type			EQU	252						;.b Art des Fonts
t_bitmap_gdos		EQU	254						;.w Flag das angibt, ob die Bitmap-Fonts über GDOS eingebunden wurden
t_bitmap_fonts		EQU	256						;.l Zeiger auf weiter Bitmap-Fonts
t_res_ptr1			EQU	260						;.l reserviert
t_res_ptr2			EQU	264						;.l reserviert
t_res_xyz3			EQU	268						;.w reserviert

;Zeiger für Bitmap-Schriften
t_pointer			EQU	270						;.l Zeiger auf den Zeichensatz
t_fonthdr			EQU	274						;.l Zeiger auf den aktuellen Font
t_offtab 			EQU	278						;.l Zeiger auf Zeichenoffsets
t_image				EQU	282						;.l Zeiger auf Fontdaten
t_iwidth 			EQU	286						;.w Breite der Fontdaten in Bytes
t_iheight			EQU	288						;.w Höhe der Fontdaten in Zeilen

;temporäre Daten für Bitmap-Text
t_eff_thicken		EQU	290						;.w Verbreiterung durch Effekte
t_act_line			EQU	292						;.w Startzeile im Textbuffer
t_add_length		EQU	294						;.w zusätzliche Länge bei v_justified
t_space_kind		EQU	296						;.w -1 = zeichenweise Dehnung

;Zeiger für Vektorschrift
t_FONT_ptr			EQU	270						;.l Zeiger auf die aktuelle FONT-Struktur
t_asc_map			EQU	274						;.l Zeiger auf die Tabelle ASCII zu Index
t_BAT_ptr			EQU	278						;.l Zeiger auf die Attribute-Tabelle (muß nicht gültig sein)
t_bin_table			EQU	282						;.l Zeiger auf eine gültige Schnellzugriffstabelle oder 0

;Maße für Vektorschriften
t_width32			EQU	300						;.l eingestellte Breite in 1/65536 Pixeln (relativer Wert)
t_height32			EQU	304						;.l eingestellte Höhe in 1/65536 Pixeln
t_point_width		EQU	308						;.l Breite in 1/65536 Punkten
t_point_height 	EQU	312						;.l Höhe in 1/65536 Punkten

t_track_index		EQU	316						;.w Nummer des Track-Index
t_track_offset		EQU	318						;.l Offset zwischen mehreren Zeichen in 1/65536 Pixel

t_left_off32		EQU	322						;.l linker Offset bei Kursivschrift
t_whole_off32		EQU	326						;.l Verbreiterung bei Kursivschrift
t_thicken32			EQU	330						;.l Verbreiterung bei Fettschrift

;temporäre Daten für Vektorschrift
t_thicken_x			EQU	340						;.l x-Anteil der Verbreiterung
t_thicken_y			EQU	344						;.l y-Anteil der Verbreiterung
t_char_x				EQU	348						;.l x-Anteil
t_char_y				EQU	352						;.l y-Anteil
t_word_x				EQU	356						;.l x-Anteil
t_word_y				EQU	360						;.l y-Anteil
t_string_x			EQU	364						;.l x-Anteil der String-Breite
t_string_y			EQU	368						;.l y-Anteil der String-Breite
t_last_x				EQU	372						;.l x-Anteil der Breite des letzten Zeichens
t_last_y				EQU	376						;.l y-Anteil der Breite des letzten Zeichens

t_gtext_spacing	EQU	380						;.w Gibt an, ob Zeichenweiten wie bei v_gtext benutzt werden sollen

t_xadd				EQU	382						;.w
t_yadd				EQU	384						;.w

;die beiden nächsten Variablen werden in der schnellen Textroutine benutzt
t_buf_x1				EQU	386						;.w x1 der Bitmap innerhalb des Textbuffers
t_buf_x2				EQU	388						;.w x2 der Bitmap innerhalb des Textbuffers

;Bitmap-Beschreibung
device_drvr			EQU	400						;.l Zeiger auf auf die Gerätetreiber-Struktur (DEVICE_DRIVER) oder 0L
bitmap_drvr			EQU	404						;.l Zeiger auf den Offscreen-Treiber-Struktur (DRIVER)
bitmap_info			EQU	410						;ORGANISATION-Struktur
bitmap_colors		EQU	410						;.l gleichzeitig darstellbare Farben
bitmap_planes		EQU	414						;.w Anzahl der Planes
bitmap_format		EQU	416						;.w Pixelformat
bitmap_flags		EQU	418						;.w Bitreihenfolge (wenn das oberste Bit gesetzt ist, wurde für die Bitmap Speicher angefordert)
bitmap_res1			EQU	420						;.w reserviert
bitmap_res2			EQU	422						;.w reserviert
bitmap_res3			EQU	424						;.w reserviert

bitmap_addr 		EQU	430						;.l Zeiger auf die Bitmap oder 0L bei Bildschirmtreibern
bitmap_width		EQU	434						;.w Bytes pro Zeile oder 0 bei Bildschirmtreibern
planes				EQU	436						;.w Anzahl der Bildebenen -1
bitmap_off_x		EQU	438						;.w x-Offset für Koordinaten
bitmap_off_y		EQU	440						;.w y-Offset für Koordinaten
bitmap_dx			EQU	442						;.w Breite der Bitmap - 1
bitmap_dy			EQU	444						;.w Höhe der Bitmap - 1
bitmap_len			EQU	446						;.l Länge der Bitmap in Bytes

;Rasteroperationen
r_saddr				EQU	450						;.l Quelladresse
r_swidth 			EQU	454						;.w Bytes pro Quellzeile
r_splanes			EQU	456						;.w Anzahl der Quellebenen - 1
r_splane_len		EQU	458						;.l Länge der kompletten Bitmap (d.h. Länge aller Ebenen!)
r_snxtword			EQU	458						;.w alternativ Abstand zum nächsten Wort der gleichen Ebene

r_daddr				EQU	470						;.l Zieladresse
r_dwidth 			EQU	474						;.w Bytes pro Zielzeile
r_dplanes			EQU	476						;.w Anzahl der Zielebenen - 1
r_dplane_len		EQU	478						;.l Länge der kompletten Bitmap (d.h. Länge aller Ebenen!)
r_dnxtword			EQU	478						;.w alternativ Abstand zum nächsten Wort der gleichen Ebene

r_fgcol				EQU	490						;.w Vordergrundfarbe
r_bgcol				EQU	492						;.w Hintergrundfarbe
r_wmode				EQU	494						;.w Verknüpfung

;Zeiger auf die Sprungtabellen
p_fbox				EQU	500						;.l Vektor für gefülltes Rechteck
p_fline				EQU	504						;.l Vektor für gefüllte Linie
p_hline				EQU	508						;.l Vektor für horizontale Linie
p_vline				EQU	512						;.l Vektor für vertikale Linie
p_line				EQU	516						;.l Vektor für schräge Linie
p_expblt	 			EQU	520						;.l Vektor für expandierenden Bitblocktransfer
p_bitblt	 			EQU	524						;.l Vektor für Bitblocktransfer
p_textblt			EQU	528						;.l Vektor für Textblt
p_scanline			EQU	532						;.l Vektor für Scanline (Seedfill)

p_set_pixel			EQU	536						;.l
p_get_pixel			EQU	540						;.l
p_transform			EQU	544						;.l
p_set_pattern		EQU	548						;.l
p_set_color_rgb	EQU	552						;.l
p_get_color_rgb	EQU	556						;.l
p_vdi_to_color		EQU	560						;.l
p_color_to_vdi		EQU	564						;.l

p_gtext				EQU	580						;.l
p_escapes			EQU	584						;.l

wk_owner				EQU	596						;.l Zeiger auf die Applikation, die zur WK gehört

;color_map_ptr
;color_remap_ptr

*/

#define WK_wr_mode      60
#define WK_l_color      70
#define WK_l_lastpix    78
#define WK_f_color      190
#define WK_f_interior   192
#define WK_f_style      194
#define WK_f_pointer    198
#define WK_f_planes     202

#define WK_bitmap_flags 418
#define WK_bitmap_addr  430
#define WK_bitmap_width	434
#define WK_bitmap_off_x	438
#define WK_bitmap_off_y 440
#define WK_r_saddr      450
#define WK_r_swidth     454
#define WK_r_splanes    456
#define WK_r_daddr      470
#define WK_r_dwidth     474
#define WK_r_dplanes    476
#define WK_r_fgcol      490
#define WK_r_bgcol      492
#define WK_r_wmode      494
#define WK_LENGTH       600
#define WK_f_saddr WK_LENGTH

#define VDI_F_HOLLOW   0
#define VDI_F_SOLID    1
#define VDI_F_PATTERN  2
#define VDI_F_HATCH    3
#define VDI_F_USER_DEF 4

#if !defined(_v_bas_ad)
#define _v_bas_ad               0x44e       // Pointer to video RAM (logical screen base)
#endif
#if !defined(LINE_A_BASE)
#define LINE_A_BASE 0x2070      // aka MAGIX_110_BASE
#define BYTES_LIN (LINE_A_BASE - 0x02)
#endif


/** **********************************************************************************************
 *
 * @brief initialisation
 *
 * @return zero for "no error"
 *
 ************************************************************************************************/
int CHostVDI::init(void)
{
   return 0;
}


/** **********************************************************************************************
 *
 * @brief de-initialisation
 *
 * @return zero for "no error"
 *
 ************************************************************************************************/
void CHostVDI::exit(void)
{
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI expands one bit deep rectangle to 32 bits
 *
 * @param[in] r                 CPU data and address registers
 * @param[in] addrOffset68k     host address of 68k memory
 *
 * The source rectangle has one bit per pixel, the destination rectangle has 32 bits per pixel.
 * The source bits select either foreground or background colour to be stored to destination,
 * depending from write mode (0..3).
 *
 ************************************************************************************************/
void CHostVDI::bitblt_expand32(uint32_t *r, uint8_t *addrOffset68k)
{
    uint16_t src_x = (uint16_t) r[0];
    uint16_t src_y = (uint16_t) r[1];
    uint16_t dst_x = (uint16_t) r[2];
    uint16_t dst_y = (uint16_t) r[3];
    uint16_t w     = (uint16_t) r[4] + 1;
    uint16_t h     = (uint16_t) r[5] + 1;
    uint32_t src_bitmap = r[8 + 4];
    uint32_t dst_bitmap = r[8 + 1];
    uint16_t src_bitmap_width_bytes = (uint16_t) r[8 + 2];
    uint16_t dst_bitmap_width_bytes = (uint16_t) r[8 + 3];
    uint32_t wrkstn = r[8 + 6];

    const uint32_t PATTERN_LENGTH = 32 * 32;    // specific for 32-bit graphics mode
    const uint32_t c_palette = WK_f_saddr + PATTERN_LENGTH;
    uint16_t fg_col_index = getAtariBE16(addrOffset68k + wrkstn + WK_r_fgcol);
    uint16_t bg_col_index = getAtariBE16(addrOffset68k + wrkstn + WK_r_bgcol);
    uint32_t fg_col = getAtariBE32(addrOffset68k + wrkstn + c_palette + (fg_col_index << 2));
    uint32_t bg_col = getAtariBE32(addrOffset68k + wrkstn + c_palette + (bg_col_index << 2));
    uint32_t wmode = getAtariBE16(addrOffset68k + wrkstn + WK_r_wmode);

    //DebugWarning2("() - 0x%08x[%u %u %u %u] ->  0x%08x[%u %u] mode %u", src_bitmap, src_y, src_y, w, h, dst_bitmap, dst_x, dst_y, wmode);

    uint8_t *pl;
    bool bVideo = (dst_bitmap >= addr68kVideo);
    if (bVideo)
    {
        //
        // destination address is host video memory, in host-endian mode
        //

        dst_bitmap -= addr68kVideo;
        pl = hostVideoAddr;
    }
    else
    {
        //
        // destination is Atari memory in big-endian format
        //

        pl = addrOffset68k;
        fg_col = htobe32(fg_col);   // store big-endian!
        bg_col = htobe32(bg_col);
    }

    // destination line pointer in bytes
    pl += dst_bitmap + dst_y * dst_bitmap_width_bytes + (dst_x << 2);

    // source line pointer in bytes
    const uint8_t *ps = addrOffset68k + src_bitmap + src_y * src_bitmap_width_bytes;
    // word offset for source line, 8 pixels per byte
    ps += (src_x >> 3);     // advance full bytes
    src_x &= 7;            // 0..7
    // src_x == 0: get bits 7..0, masks 0x80, 0X40, ... , 0x01
    //          1: get bits 6..0, masks 0x40, ..
    //          7: get bit 0, masks 0x01
    uint8_t first_mask = 0x80 >> src_x;

    while(h)
    {
        unsigned wl = w;
        uint8_t mask = first_mask;
        uint32_t *plw = (uint32_t *) pl;
        const uint8_t *psl = ps;

        //
        // loop over bytes
        //

        while (wl)
        {
            // get source byte
            uint8_t v = *psl++;

            //
            // loop over bits
            //

            do
            {
                bool set = v & mask;
                switch(wmode)
                {
                    // replace mode
                    case 0:
                        *plw = (set) ? fg_col : bg_col;
                        break;

                    // transparent mode
                    case 1:
                        if (set)
                        {
                            *plw = fg_col;
                        }
                        break;

                    // invert mode
                    case 2:
                        if (set)
                        {
                            *plw = ~*plw;
                        }
                        break;

                    // erase mode
                    case 3:
                        if (set)
                        {
                            *plw = bg_col;
                        }
                        break;
                }

                plw++;           // advance destination pointer
                wl--;           // decrement pixel line counter
                mask >>= 1;
            }
            while(mask && wl);
            mask = 0x80;        // next byte starts with bit 7
        }

        ps += src_bitmap_width_bytes;
        pl += dst_bitmap_width_bytes;
        h--;
    }

    if (bVideo)
    {
        atomic_store(&gbAtariVideoBufChanged, true);
    }
}


typedef void tfBitblPix(uint32_t *dst, const uint32_t *src);


// endianess does not matter here
static void bitBltPix0_White(uint32_t *dst, const uint32_t *src)
{
    (void) src;
    *dst = 0xffffffff;
}


// matching endianess
static void bitBltPix1_SrcAndDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = *src & *dst;
}
// big-endian to host-endian
static void bitBltPix1_SrcAndDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = be32toh(*src) & *dst;
}
// host-endian to big-endian
static void bitBltPix1_SrcAndDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(*src & be32toh(*dst));
}


// matching endianess
static void bitBltPix2_SrcAndNotDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = *src & ~*dst;
}
// big-endian to host-endian
static void bitBltPix2_SrcAndNotDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = be32toh(*src) & ~*dst;
}
// host-endian to big-endian
static void bitBltPix2_SrcAndNotDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(*src & ~be32toh(*dst));
}


// matching endianess
static void bitBltPix3_Replace_(uint32_t *dst, const uint32_t *src)
{
    *dst = *src;
}
// big-endian to host-endian
static void bitBltPix3_Replace_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = be32toh(*src);
}
// host-endian to big-endian
static void bitBltPix3_Replace_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(*src);
}


// matching endianess
static void bitBltPix4_NotSrcAndDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = ~*src & *dst;
}
// big-endian to host-endian
static void bitBltPix4_NotSrcAndDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = ~be32toh(*src) & *dst;
}
// host-endian to big-endian
static void bitBltPix4_NotSrcAndDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(~*src & be32toh(*dst));
}


// endianess does not matter here
static void bitBltPix5_Dummy(uint32_t *dst, const uint32_t *src)
{
    (void) dst;
    (void) src;
}


// matching endianess
static void bitBltPix6_SrcXorDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = *src ^ *dst;
}
// big-endian to host-endian
static void bitBltPix6_SrcXorDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = ~be32toh(*src) ^ *dst;
}
// host-endian to big-endian
static void bitBltPix6_SrcXorDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(*src ^ be32toh(*dst));
}


// matching endianess
static void bitBltPix7_SrcOrDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = *src | *dst;
}
// big-endian to host-endian
static void bitBltPix7_SrcOrDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = ~be32toh(*src) | *dst;
}
// host-endian to big-endian
static void bitBltPix7_SrcOrDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(*src | be32toh(*dst));
}


// matching endianess
static void bitBltPix8_NotSrcOrDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = ~(*src | *dst);
}
// big-endian to host-endian
static void bitBltPix8_NotSrcOrDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = ~(be32toh(*src) | *dst);
}
// host-endian to big-endian
static void bitBltPix8_NotSrcOrDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(~(*src | be32toh(*dst)));
}


// matching endianess
static void bitBltPix9_NotSrcXorDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = ~(*src ^ *dst);
}
// big-endian to host-endian
static void bitBltPix9_NotSrcXorDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = ~(be32toh(*src) ^ *dst);
}
// host-endian to big-endian
static void bitBltPix9_NotSrcXorDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(~(*src ^ be32toh(*dst)));
}


// endianess does not matter here
static void bitBltPix10_NotDst(uint32_t *dst, const uint32_t *src)
{
    (void) src;
    *dst = ~*dst;
}


// matching endianess
static void bitBltPix11_SrcOrNotDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = *src | ~*dst;
}
// big-endian to host-endian
static void bitBltPix11_SrcOrNotDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = be32toh(*src) | ~*dst;
}
// host-endian to big-endian
static void bitBltPix11_SrcOrNotDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(*src | ~be32toh(*dst));
}


// matching endianess
static void bitBltPix12_NotSrc_(uint32_t *dst, const uint32_t *src)
{
    *dst = ~*src;
}
// big-endian to host-endian
static void bitBltPix12_NotSrc_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = be32toh(~*src);
}
// host-endian to big-endian
static void bitBltPix12_NotSrc_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(~*src);
}


// matching endianess
static void bitBltPix13_NotSrcOrDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = ~*src | *dst;
}
// big-endian to host-endian
static void bitBltPix13_NotSrcOrDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = ~be32toh(*src) | *dst;
}
// host-endian to big-endian
static void bitBltPix13_NotSrcOrDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(~*src | be32toh(*dst));
}


// matching endianess
static void bitBltPix14_NotSrcAndDst_(uint32_t *dst, const uint32_t *src)
{
    *dst = ~(*src & *dst);
}
// big-endian to host-endian
static void bitBltPix14_NotSrcAndDst_bh(uint32_t *dst, const uint32_t *src)
{
    *dst = ~(be32toh(*src) & *dst);
}
// host-endian to big-endian
static void bitBltPix14_NotSrcAndDst_hb(uint32_t *dst, const uint32_t *src)
{
    *dst = htobe32(~(*src & be32toh(*dst)));
}


// endianess does not matter here
static void bitBltPix15_Black(uint32_t *dst, const uint32_t *src)
{
    (void) src;
    *dst = 0;
}


#if 0
/** **********************************************************************************************
 *
 * @brief Bitblit helper
 *
 * @param[in] dst       destination pixel pointer
 * @param[in] src       source pixel pointer
 * @param[in] wmode     write mode
 *
 ************************************************************************************************/
inline static void bitblt_pixel(uint32_t *dst, const uint32_t *src, unsigned wmode)
{
    switch(wmode)
    {
        // all white
        case 0:
            *dst = 0xffffffff;
            break;

        // src AND dest
        case 1:
            *dst = be32toh(*src) & *dst;
            break;

        // src AND (NOT dest)
        case 2:
            *dst = *src & ~(*dst);
            break;

        // replace
        case 3:
            *dst = *src;
            break;

		// (NOT src) AND dest (erase)
        case 4:
            *dst = ~(*src) & *dst;
            break;

		// dest (nop, dummy)
        case 5:
            break;

		// src XOR dest
        case 6:
            *dst = *src ^ *dst;
            break;

		// src OR dest
        case 7:
            *dst = *src | *dst;
            break;

		// NOT (src OR dest)
        case 8:
            *dst = ~(*src | *dst);
            break;

		// NOT (src XOR dest)
        case 9:
            *dst = ~(*src ^ *dst);
            break;

		// NOT dest
        case 10:
            *dst = ~*dst;
            break;

		// src OR (NOT dest)
        case 11:
            *dst = *src | ~(*dst);
            break;

		// NOT src
        case 12:
            *dst = ~*src;
            break;

		// (NOT src) OR dest
        case 13:
            *dst = ~*src | *dst;
            break;

		// NOT (src AND dest)
        case 14:
            *dst = ~(*src & *dst);
            break;

        // all black
        case 15:
            *dst = 0x00000000;
            break;
    }
}
#endif


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI copies solid rectangle, 32 bit
 *
 * @param[in] r                 CPU data and address registers
 * @param[in] addrOffset68k     host address of 68k memory
 *
 ************************************************************************************************/
void CHostVDI::bitblt_solid32(uint32_t *r, uint8_t *addrOffset68k)
{
    uint16_t src_x = (uint16_t) r[0];
    uint16_t src_y = (uint16_t) r[1];
    uint16_t dst_x = (uint16_t) r[2];
    uint16_t dst_y = (uint16_t) r[3];
    uint16_t w     = (uint16_t) r[4] + 1;
    uint16_t h     = (uint16_t) r[5] + 1;
    uint32_t wrkstn = r[8 + 6];

    uint32_t src_bitmap = getAtariBE32(addrOffset68k + wrkstn + WK_r_saddr);
    uint32_t dst_bitmap = getAtariBE32(addrOffset68k + wrkstn + WK_r_daddr);
    uint16_t src_bitmap_width_bytes = getAtariBE16(addrOffset68k + wrkstn + WK_r_swidth);
    uint16_t dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + wrkstn + WK_r_dwidth);
    uint16_t src_bitmap_planes = getAtariBE16(addrOffset68k + wrkstn + WK_r_splanes);
    uint16_t dst_bitmap_planes = getAtariBE16(addrOffset68k + wrkstn + WK_r_dplanes);

    if (src_bitmap_planes != dst_bitmap_planes)
    {
        DebugError2("() -- bit depth mismatch");
        return;
    }

    uint32_t wmode = getAtariBE16(addrOffset68k + wrkstn + WK_r_wmode);

    //DebugWarning2("() - 0x%08x[%u %u %u %u] ->  0x%08x[%u %u] mode %u", src_bitmap, src_y, src_y, w, h, dst_bitmap, dst_x, dst_y, wmode);

    uint8_t *dest_p;
    bool bVideoDest = (dst_bitmap >= addr68kVideo);
    if (bVideoDest)
    {
        dst_bitmap -= addr68kVideo;
        dest_p = hostVideoAddr;
    }
    else
    {
        dest_p = addrOffset68k;
    }

    const uint8_t *source_p;
    bool bVideoSrc = (src_bitmap >= addr68kVideo);
    if (bVideoSrc)
    {
        src_bitmap -= addr68kVideo;
        source_p = hostVideoAddr;
    }
    else
    {
        source_p = addrOffset68k;
    }

    // destination line pointer in bytes
    dest_p += dst_bitmap + dst_y * dst_bitmap_width_bytes + (dst_x << 2);

    // source line pointer in bytes
    source_p += src_bitmap + src_y * src_bitmap_width_bytes + (src_x << 2);

    tfBitblPix *pBitblt;
    switch(wmode)
    {
        // all white
        case 0:
            pBitblt = bitBltPix0_White;
            break;

        // src AND dest
        case 1:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix1_SrcAndDst_;    // no endian conversion
            else
            if (bVideoDest)
                pBitblt = bitBltPix1_SrcAndDst_bh;
            else
                pBitblt = bitBltPix1_SrcAndDst_hb;
            break;

        // src AND (NOT dest)
        case 2:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix2_SrcAndNotDst_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix2_SrcAndNotDst_bh;
            else
                pBitblt = bitBltPix2_SrcAndNotDst_hb;
            break;

        // replace
        case 3:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix3_Replace_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix3_Replace_bh;
            else
                pBitblt = bitBltPix3_Replace_hb;
            break;

		// (NOT src) AND dest (erase)
        case 4:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix4_NotSrcAndDst_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix4_NotSrcAndDst_bh;
            else
                pBitblt = bitBltPix4_NotSrcAndDst_hb;
            break;

		// dest (nop, dummy)
        case 5:
            pBitblt = bitBltPix5_Dummy;
            break;

		// src XOR dest
        case 6:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix6_SrcXorDst_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix6_SrcXorDst_bh;
            else
                pBitblt = bitBltPix6_SrcXorDst_hb;
            break;

		// src OR dest
        case 7:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix7_SrcOrDst_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix7_SrcOrDst_bh;
            else
                pBitblt = bitBltPix7_SrcOrDst_hb;
            break;

		// NOT (src OR dest)
        case 8:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix8_NotSrcOrDst_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix8_NotSrcOrDst_bh;
            else
                pBitblt = bitBltPix8_NotSrcOrDst_hb;
            break;

		// NOT (src XOR dest)
        case 9:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix9_NotSrcXorDst_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix9_NotSrcXorDst_bh;
            else
                pBitblt = bitBltPix9_NotSrcXorDst_hb;
            break;

		// NOT dest
        case 10:
            pBitblt = bitBltPix10_NotDst;
            break;

		// src OR (NOT dest)
        case 11:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix11_SrcOrNotDst_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix11_SrcOrNotDst_bh;
            else
                pBitblt = bitBltPix11_SrcOrNotDst_hb;
            break;

		// NOT src
        case 12:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix12_NotSrc_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix12_NotSrc_bh;
            else
                pBitblt = bitBltPix12_NotSrc_hb;
            break;

		// (NOT src) OR dest
        case 13:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix13_NotSrcOrDst_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix13_NotSrcOrDst_bh;
            else
                pBitblt = bitBltPix13_NotSrcOrDst_hb;
            break;

		// NOT (src AND dest)
        case 14:
            if (bVideoDest == bVideoSrc)
                pBitblt = bitBltPix14_NotSrcAndDst_;
            else
            if (bVideoDest)
                pBitblt = bitBltPix14_NotSrcAndDst_bh;
            else
                pBitblt = bitBltPix14_NotSrcAndDst_hb;
            break;

        // all black
        case 15:
            pBitblt = bitBltPix15_Black;
            break;
    }

    if (source_p > dest_p)
    {
        //
        // incremental loop
        //

        dst_bitmap_width_bytes -= (w << 2);
        src_bitmap_width_bytes -= (w << 2);
        while(h)
        {
            unsigned wl = w;
            while (wl)
            {
                pBitblt((uint32_t *) dest_p, (const uint32_t *) source_p);
                source_p += 4;
                dest_p += 4;
                wl--;
            }
            dest_p += dst_bitmap_width_bytes;
            source_p += src_bitmap_width_bytes;
            h--;
        }
    }
    else
    {
        //
        // decremental loop
        //

        dest_p += (h - 1) * dst_bitmap_width_bytes + (w << 2);
        source_p += (h - 1) * src_bitmap_width_bytes + (w << 2);

        dst_bitmap_width_bytes -= (w << 2);
        src_bitmap_width_bytes -= (w << 2);
        while(h)
        {
            unsigned wl = w;
            while (wl)
            {
                source_p -= 4;
                dest_p -= 4;
                pBitblt((uint32_t *) dest_p, (const uint32_t *) source_p);
                wl--;
            }
            dest_p -= dst_bitmap_width_bytes;
            source_p -= src_bitmap_width_bytes;
            h--;
        }
    }

    if (bVideoDest)
    {
        atomic_store(&gbAtariVideoBufChanged, true);
    }
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI draws solid rectangle with fixed colour, no pattern
 *
 * @param[in] r                 CPU data and address registers
 * @param[in] addrOffset68k     host address of 68k memory
 *
 ************************************************************************************************/
void CHostVDI::fbox_solid32(uint32_t *r, uint8_t *addrOffset68k)
{
    /*
    DebugWarning2("() - dx = 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x",
                    r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]);
    DebugWarning2("() - ax = 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x",
                    r[8 + 0], r[8 + 1], r[8 + 2], r[8 + 3], r[8 + 4], r[8 + 5], r[8 + 6], r[8 + 7]);
    */

    uint16_t x1 = (uint16_t) r[0];
    uint16_t y1 = (uint16_t) r[1];
    uint16_t x2 = (uint16_t) r[2];
    uint16_t y2 = (uint16_t) r[3];
    uint16_t bl = (uint16_t) r[4];
    uint32_t v = r[5];                  // colour value, host endian
    uint32_t dst_addr = r[8 + 1];

    bool bVideo = (dst_addr >= addr68kVideo);

    if (bVideo)
    {
        //
        // destination is host video memory in host-endian format
        //

        dst_addr -= addr68kVideo;
        uint8_t *pl = hostVideoAddr + dst_addr + y1 * bl + (x1 << 2);   // line pointer in bytes
        x2 -= x1;
        y2 -= y1;
        y2++;
        while (y2)
        {
            uint32_t *p = (uint32_t *) pl;  // current line as word pointer
            for (int x = x2; x >= 0; x--)
            {
                *p++ = v;
            }
            pl += bl;   // next line
            y2--;
        }

        atomic_store(&gbAtariVideoBufChanged, true);
    }
    else
    {
        //
        // destination is Atari memory in big-endian format
        //

        uint8_t *pl = addrOffset68k + dst_addr + y1 * bl + (x1 << 2);   // line pointer in bytes
        x2 -= x1;
        y2 -= y1;
        y2++;
        while (y2)
        {
            uint32_t *p = (uint32_t *) pl;  // current line as word pointer
            for (int x = x2; x >= 0; x--)
            {
                *p++ = htobe32(v);
            }
            pl += bl;   // next line
            y2--;
        }
    }
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI draws rectangle
 *
 * @param[in] r                 CPU data and address registers
 * @param[in] addrOffset68k     host address of 68k memory
 *
 * Used for vr_recfl() for rectangles
 *
 ************************************************************************************************/
void CHostVDI::fbox32(uint32_t *r, uint8_t *addrOffset68k)
{
    uint16_t x1 = (uint16_t) r[0];
    uint16_t y1 = (uint16_t) r[1];
    uint16_t x2 = (uint16_t) r[2];
    uint16_t y2 = (uint16_t) r[3];
    uint32_t wrkstn  = r[8 + 6];

    uint16_t f_interior = getAtariBE16(addrOffset68k + wrkstn + WK_f_interior);
    uint16_t f_style = getAtariBE16(addrOffset68k + wrkstn + WK_f_style);
    uint16_t wr_mode = getAtariBE16(addrOffset68k + wrkstn + WK_wr_mode);
    const uint32_t PATTERN_LENGTH = 32 * 32;    // specific for 32-bit graphics mode
    const uint32_t c_palette = WK_f_saddr + PATTERN_LENGTH;
    uint16_t col_index = getAtariBE16(addrOffset68k + wrkstn + WK_f_color);
    uint32_t fg_col = getAtariBE32(addrOffset68k + wrkstn + c_palette + (col_index << 2));
    uint32_t bg_col = 0xffffffff;       // full white

    uint32_t dst_bitmap;
    uint16_t dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_width);
    if (dst_bitmap_width_bytes == 0)
    {
        // screen (host-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + _v_bas_ad);
        dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + BYTES_LIN);
    }
    else
    {
        // offscreen bitmap (big-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + wrkstn + WK_bitmap_addr);
        uint16_t bitmap_off_x = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_off_x);
        uint16_t bitmap_off_y = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_off_y);
        x1 -= bitmap_off_x;
        x2 -= bitmap_off_x;
        y1 -= bitmap_off_y;
        y2 -= bitmap_off_y;
    }

    //DebugWarning2("() - 0x%08x[%u %u] up to [%u %u] mode %u, interior 0x%04x, col 0x%08x", dst_bitmap, x1, y1, x2, y2, wr_mode, f_interior, fg_col);

    bool bVideo = (dst_bitmap >= addr68kVideo);
    uint8_t *pl;
    if (bVideo)
    {
        //
        // destination is host video memory in host-endian format
        //

        dst_bitmap -= addr68kVideo;
        pl = hostVideoAddr + dst_bitmap + y1 * dst_bitmap_width_bytes + (x1 << 2);   // line pointer in bytes
    }
    else
    {
        //
        // destination is Atari memory in big-endian format
        //

        pl = addrOffset68k + dst_bitmap + y1 * dst_bitmap_width_bytes + (x1 << 2);   // line pointer in bytes
        fg_col = htobe32(fg_col);
    }

    x2 -= x1;       // x2 = w - 1
    y2 -= y1;
    y2++;           // y2 = h

    if ((wr_mode == 0) && ((col_index == 0) ||
                           (f_interior == VDI_F_SOLID) ||
                           ((f_interior == VDI_F_PATTERN) && (f_style == 8))))
    {
        //
        // solid rectangle: fast, simple function
        //

        while (y2)
        {
            uint32_t *p = (uint32_t *) pl;  // current line as word pointer
            for (int x = x2; x >= 0; x--)
            {
                *p++ = fg_col;
            }
            pl += dst_bitmap_width_bytes;   // next line
            y2--;
        }
    }
    else
    {
        //
        // Complicated case: different write modes and patterns
        //

        // get fill pattern: 16 x 16 bits or 16 x 16 32-bit values (possible only for user-defined pattern)
        uint32_t f_pointer = getAtariBE32(addrOffset68k + wrkstn + WK_f_pointer);
        uint16_t f_planes = getAtariBE16(addrOffset68k + wrkstn + WK_f_planes);     // 0 or 31


        //
        // Note that the pattern origin is not (x1,y1), but (0,0). This means that
        // eg. with x=1 and y=2 we start with the second column and third line of the pattern.
        //

        unsigned patx0 = x1 & 15;
        uint16_t bitmap_off_y = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_off_y);
        unsigned paty = (y1 + bitmap_off_y) & 15;   // TODO: Why this offset? MVDI does it this way.

        if (f_planes == 0)
        {

            //
            // monochrome pattern
            //

            const uint16_t *ppattern = (const uint16_t *) (addrOffset68k + f_pointer);
            while (y2)
            {
                // get pattern for line and rotate-left pattern to match x
                uint16_t pattern = be16toh(ppattern[paty]);
                pattern = (pattern << patx0) | (pattern >> (16 - patx0));
                uint32_t *ppl = (uint32_t *) pl;  // current line as word pointer

                for (int x = x2; x >= 0; x--)
                {
                    bool set = pattern & 0x8000;

                    uint32_t *ppixel = (uint32_t *) ppl;
                    switch(wr_mode)
                    {
                        // replace mode
                        case 0:
                            *ppixel = (set) ? fg_col : bg_col;
                            break;

                        // transparent mode
                        case 1:
                            if (set)
                            {
                                *ppixel = fg_col;
                            }
                            break;

                        // invert mode
                        case 2:
                            if (set)
                            {
                                *ppixel = ~*ppixel;
                            }
                            break;

                        // reverse transparent (erase)
                        case 3:
                            if (!set)
                            {
                                *ppixel = fg_col;
                            }
                            break;
                    }

                    ppl++;      // next destination column
                    pattern = (pattern << 1) | (pattern >> (16 - 1));       // next pattern column
                }

                pl += dst_bitmap_width_bytes;   // next line
                y2--;           // next destination line
                paty++;         // next pattern line
                paty &= 15;     // wrap pattern line
            }
        }
        else
        {
            //
            // user-defined colour pattern
            //

            if (col_index != 1)
            {
                DebugWarning2("() -- For user-defined colour pattern, fg colour should be 1, not %u", col_index);
            }
            if (wr_mode != 0)
            {
                DebugWarning2("() -- For user-defined colour pattern, write-mode must be REPLACE, not %u", wr_mode);
            }

            const uint32_t *ppattern = (const uint32_t *) (addrOffset68k + f_pointer);
            while (y2)
            {
                uint32_t *ppl = (uint32_t *) pl;  // current line as word pointer
                unsigned patx = patx0;

                for (int x = x2; x >= 0; x--)
                {
                    uint32_t pattern = ppattern[(paty << 4) + patx];        // big-endian
                    if (bVideo)
                    {
                        pattern = be32toh(pattern);     // host-endian
                    }

                    *ppl = pattern;

                    ppl++;      // next destination column
                    patx = (patx + 1) & 15;       // next pattern column
                }

                pl += dst_bitmap_width_bytes;   // next line
                y2--;           // next destination line
                paty++;         // next pattern line
                paty &= 15;     // wrap pattern line
            }
        }
    }

    if (bVideo)
    {
        atomic_store(&gbAtariVideoBufChanged, true);
    }
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI draws fill-patterned horizontal line to 32 bits
 *
 * @param[in] r                 CPU data and address registers
 * @param[in] addrOffset68k     host address of 68k memory
 *
 * Used for v_ellipse() and vr_recfl() for polygons (non-rectangles). These forms
 * are drawn as sequence of horizontal lines.
 *
 * @note We ignore bitmap_off_x/y, because it seems to be unnecessary.
 *
 ************************************************************************************************/
void CHostVDI::fline32(uint32_t *r, uint8_t *addrOffset68k)
{
    uint16_t x1 = (uint16_t) r[0];
    uint16_t y  = (uint16_t) r[1];
    uint16_t x2 = (uint16_t) r[2];
    uint16_t wr_mode   = (uint16_t) r[7];
    uint32_t wrkstn  = r[8 + 6];
    uint16_t col_index = getAtariBE16(addrOffset68k + wrkstn + WK_f_color);
    // get fill pattern: 16 x 16 bits or 16 x 16 32-bit values (possible only for user-defined pattern)
    uint32_t f_pointer = getAtariBE32(addrOffset68k + wrkstn + WK_f_pointer);
    uint16_t f_planes = getAtariBE16(addrOffset68k + wrkstn + WK_f_planes);     // 0 or 31
    unsigned paty = y & 15;

    if (f_planes == 0)
    {
        /*
        * monochrome fill pattern: extract respective line and call hline()
        */

        const uint16_t *ppattern = (const uint16_t *) (addrOffset68k + f_pointer);
        // get pattern for line
        uint16_t pattern = be16toh(ppattern[paty]);

        // write pattern to 68k register in order to call hline()
        r[6] = pattern;

        // hack l_color -> f_color and restore later
        uint16_t l_col_index = getAtariBE16(addrOffset68k + wrkstn + WK_l_color);
        uint16_t f_col_index = getAtariBE16(addrOffset68k + wrkstn + WK_f_color);
        setAtariBE16(addrOffset68k + wrkstn + WK_l_color, f_col_index);
        hline32(r, addrOffset68k);
        setAtariBE16(addrOffset68k + wrkstn + WK_l_color, l_col_index);
        return;
    }

    /*
    * (user defined) colour fill pattern: write to bitmap
    */

    uint32_t dst_bitmap;
    uint16_t dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_width);
    if (dst_bitmap_width_bytes == 0)
    {
        // screen (host-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + _v_bas_ad);
        dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + BYTES_LIN);
    }
    else
    {
        // offscreen bitmap (big-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + wrkstn + WK_bitmap_addr);
    }

    //DebugWarning2("() - 0x%08x[%u %u] up to [%u %u] mode %u, interior 0x%04x, col 0x%08x", dst_bitmap, x1, y1, x2, y2, wr_mode, f_interior, fg_col);

    bool bVideo = (dst_bitmap >= addr68kVideo);
    uint8_t *pl;
    if (bVideo)
    {
        //
        // destination is host video memory in host-endian format
        //

        dst_bitmap -= addr68kVideo;
        pl = hostVideoAddr + dst_bitmap + y * dst_bitmap_width_bytes + (x1 << 2);   // line pointer in bytes
    }
    else
    {
        //
        // destination is Atari memory in big-endian format
        //

        pl = addrOffset68k + dst_bitmap + y * dst_bitmap_width_bytes + (x1 << 2);   // line pointer in bytes
    }

    x2 -= x1;       // x2 = w - 1
    unsigned patx0 = x1 & 15;

    if (col_index != 1)
    {
        DebugWarning2("() -- For user-defined colour pattern, fg colour should be 1, not %u", col_index);
    }
    if (wr_mode != 0)
    {
        DebugWarning2("() -- For user-defined colour pattern, write-mode must be REPLACE, not %u", wr_mode);
    }

    const uint32_t *ppattern = (const uint32_t *) (addrOffset68k + f_pointer);
    uint32_t *ppl = (uint32_t *) pl;  // current line as word pointer
    unsigned patx = patx0;

    for (int x = x2; x >= 0; x--)
    {
        uint32_t pattern = ppattern[(paty << 4) + patx];        // big-endian
        if (bVideo)
        {
            pattern = be32toh(pattern);     // host-endian
        }

        *ppl = pattern;

        ppl++;      // next destination column
        patx = (patx + 1) & 15;       // next pattern column
    }

    if (bVideo)
    {
        atomic_store(&gbAtariVideoBufChanged, true);
    }
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI draws patterned horizontal line to 32 bits
 *
 * @param[in] r                 CPU data and address registers
 * @param[in] addrOffset68k     host address of 68k memory
 *
 ************************************************************************************************/
void CHostVDI::hline32(uint32_t *r, uint8_t *addrOffset68k)
{
    uint16_t x1 = (uint16_t) r[0];
    uint16_t y  = (uint16_t) r[1];
    uint16_t x2 = (uint16_t) r[2];
    uint16_t pattern = (uint16_t) r[6];
    uint16_t wr_mode = (uint16_t) r[7];
    uint32_t wrkstn  = r[8 + 6];

    const uint32_t PATTERN_LENGTH = 32 * 32;    // specific for 32-bit graphics mode
    const uint32_t c_palette = WK_f_saddr + PATTERN_LENGTH;
    uint16_t col_index = getAtariBE16(addrOffset68k + wrkstn + WK_l_color);
    uint32_t fg_col = getAtariBE32(addrOffset68k + wrkstn + c_palette + (col_index << 2));
    uint32_t bg_col = 0xffffffff;       // full white

    uint32_t dst_bitmap;
    uint16_t dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_width);
    if (dst_bitmap_width_bytes == 0)
    {
        // screen (host-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + _v_bas_ad);
        dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + BYTES_LIN);
    }
    else
    {
        // offscreen bitmap (big-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + wrkstn + WK_bitmap_addr);
        uint16_t bitmap_off_x = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_off_x);
        uint16_t bitmap_off_y = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_off_y);
        x1 -= bitmap_off_x;
        x2 -= bitmap_off_x;
        y -= bitmap_off_y;
    }

    //DebugWarning2("() - 0x%08x[%u %u] up to [%u %u] mode %u, pat 0x%04x, col 0x%08x", dst_bitmap, x1, y, x2, y, wmode, pattern, fg_col);

    if ((wr_mode == 1) && (pattern == 0xffff))
    {
        wr_mode = 0;      // transparent and all bits set is solid
    }

    /*
    * Distinguish screen and offscreen buffer and early handle simple lines
    */

    uint8_t *pl;
    bool bVideo = (dst_bitmap >= addr68kVideo);
    if (bVideo)
    {
        dst_bitmap -= addr68kVideo;
        pl = hostVideoAddr + dst_bitmap + y * dst_bitmap_width_bytes + (x1 << 2);   // line pointer in bytes

        if ((wr_mode == 0) && (pattern == 0xffff))
        {
            uint32_t *ppixel = (uint32_t *) pl;
            // solid line
            for (unsigned x = x1; x <= x2; x++)
            {
                *ppixel++ = fg_col;
            }

            atomic_store(&gbAtariVideoBufChanged, true);
            return;
        }
    }
    else
    {
        pl = addrOffset68k + dst_bitmap + y * dst_bitmap_width_bytes + (x1 << 2);   // line pointer in bytes
        fg_col = htobe32(fg_col);     // offscreen bitmap is organised as big endian

        if ((wr_mode == 0) && (pattern == 0xffff))
        {
            uint32_t *ppixel = (uint32_t *) pl;
            // solid line
            for (unsigned x = x1; x <= x2; x++)
            {
                *ppixel++ = fg_col;
            }
            return;
        }
    }

    /*
    * write-mode simplifications
    */

    if (wr_mode == 3)
    {
        pattern = ~pattern;
        wr_mode = 1;
    }

    // rotate-left pattern by (x1 & 15)
    unsigned n = x1 & 15;
    pattern = (pattern << n) | (pattern >> (16 - n));

    //
    // outer loop: pattern bit 0..15
    //

    x2 -= x1;
    x1 = 0;
    unsigned count = MIN(16, x2 + 1);
    do
    {
        bool set = pattern & 0x8000;

        //
        // inner loop: pixels with same pattern bit, distance 16 pixels
        //

        int x = 0;
        uint8_t *ppl = pl;
        do
        {
            uint32_t *ppixel = (uint32_t *) ppl;
            switch(wr_mode)
            {
                // replace mode
                case 0:
                    *ppixel = (set) ? fg_col : bg_col;
                    break;

                // transparent mode
                case 1:
                    if (set)
                    {
                        *ppixel = fg_col;
                    }
                    break;

                // invert mode
                case 2:
                    if (set)
                    {
                        *ppixel = ~*ppixel;
                    }
                    break;
            }

            x += 16;
            ppl += sizeof(uint32_t) << 4;
        } while (x <= (x2 - x1));

        x1++;
        pl += sizeof(uint32_t);
        pattern <<= 1;
        count--;
    } while (count);

    if (bVideo)
    {
        atomic_store(&gbAtariVideoBufChanged, true);
    }
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI draws patterned horizontal line to 32 bits
 *
 * @param[in] r                 CPU data and address registers
 * @param[in] addrOffset68k     host address of 68k memory
 *
 ************************************************************************************************/
void CHostVDI::vline32(uint32_t *r, uint8_t *addrOffset68k)
{
    uint16_t x  = (uint16_t) r[0];
    uint16_t y1 = (uint16_t) r[1];
    uint16_t y2 = (uint16_t) r[3];
    uint16_t pattern = (uint16_t) r[6];
    uint16_t wr_mode   = (uint16_t) r[7];
    uint32_t wrkstn  = r[8 + 6];

    const uint32_t PATTERN_LENGTH = 32 * 32;    // specific for 32-bit graphics mode
    const uint32_t c_palette = WK_f_saddr + PATTERN_LENGTH;
    uint16_t col_index = getAtariBE16(addrOffset68k + wrkstn + WK_l_color);
    uint32_t fg_col = getAtariBE32(addrOffset68k + wrkstn + c_palette + (col_index << 2));
    uint32_t bg_col = 0xffffffff;       // full white

    uint32_t dst_bitmap;
    uint16_t dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_width);
    if (dst_bitmap_width_bytes == 0)
    {
        // screen (host-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + _v_bas_ad);
        dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + BYTES_LIN);
    }
    else
    {
        // offscreen bitmap (big-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + wrkstn + WK_bitmap_addr);
        uint16_t bitmap_off_x = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_off_x);
        uint16_t bitmap_off_y = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_off_y);
        x -= bitmap_off_x;
        y1 -= bitmap_off_y;
        y2 -= bitmap_off_y;
    }

    //DebugWarning2("() - 0x%08x[%u %u] up to [%u %u] mode %u, pat 0x%04x, col 0x%08x", dst_bitmap, x, y1, x, y2, wmode, pattern, fg_col);

    if ((wr_mode == 1) && (pattern == 0xffff))
    {
        wr_mode = 0;      // transparent and all bits set is solid
    }

    /*
    * Distinguish screen and offscreen buffer and early handle simple lines
    */

    uint8_t *pl;
    bool bVideo = (dst_bitmap >= addr68kVideo);
    if (bVideo)
    {
        dst_bitmap -= addr68kVideo;
        pl = hostVideoAddr + dst_bitmap + y1 * dst_bitmap_width_bytes + (x << 2);   // line pointer in bytes

        if ((wr_mode == 0) && (pattern == 0xffff))
        {
            uint32_t *ppixel = (uint32_t *) pl;
            // solid line
            for (unsigned y = y1; y <= y2; y++)
            {
                *ppixel = fg_col;
                ppixel += (dst_bitmap_width_bytes >> 2);
            }

            atomic_store(&gbAtariVideoBufChanged, true);
            return;
        }
    }
    else
    {
        pl = addrOffset68k + dst_bitmap + y1 * dst_bitmap_width_bytes + (x << 2);   // line pointer in bytes
        fg_col = htobe32(fg_col);     // offscreen bitmap is organised as big endian

        if ((wr_mode == 0) && (pattern == 0xffff))
        {
            uint32_t *ppixel = (uint32_t *) pl;
            // solid line
            for (unsigned y = y1; y <= y2; y++)
            {
                *ppixel++ = htobe32(fg_col);
                ppixel += (dst_bitmap_width_bytes >> 2);
            }
            return;
        }
    }

    /*
    * write-mode simplifications
    */

    if (wr_mode == 3)
    {
        pattern = ~pattern;
        wr_mode = 1;
    }

    // TODO: why is vertical pattern not rotated like horizontal one?

    //
    // outer loop: pattern bit 0..15
    //

    y2 -= y1;
    y1 = 0;
    unsigned count = MIN(16, y2 + 1);
    do
    {
        bool set = pattern & 0x8000;

        //
        // inner loop: pixels with same pattern bit, distance 16 pixels
        //

        int y = 0;
        uint8_t *ppl = pl;
        do
        {
            uint32_t *ppixel = (uint32_t *) ppl;
            switch(wr_mode)
            {
                // replace mode
                case 0:
                    *ppixel = (set) ? fg_col : bg_col;
                    break;

                // transparent mode
                case 1:
                    if (set)
                    {
                        *ppixel = fg_col;
                    }
                    break;

                // invert mode
                case 2:
                    if (set)
                    {
                        *ppixel = ~*ppixel;
                    }
                    break;
            }

            y += 16;
            ppl += dst_bitmap_width_bytes << 4;
        } while (y <= (y2 - y1));

        y1++;
        pl += dst_bitmap_width_bytes;
        pattern <<= 1;
        count--;
    } while (count);

    if (bVideo)
    {
        atomic_store(&gbAtariVideoBufChanged, true);
    }
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI draws arbitrary line to 32 bits
 *
 * @param[in] r                 CPU data and address registers
 * @param[in] addrOffset68k     host address of 68k memory
 *
 * @note We ignore bitmap_off_x/y, because it seems to be unnecessary.
 *
 * Horizontal and vertical lines are handled separately
 *
 ************************************************************************************************/
void CHostVDI::line32(uint32_t *r, uint8_t *addrOffset68k)
{
    uint16_t x1 = (uint16_t) r[0];
    uint16_t y1 = (uint16_t) r[1];
    uint16_t x2 = (uint16_t) r[2];      // x2 >= x1 always
    uint16_t y2 = (uint16_t) r[3];
    uint16_t pattern = (uint16_t) r[6];
    uint16_t wr_mode = (uint16_t) r[7];
    uint32_t wrkstn = r[8 + 6];

    const uint32_t PATTERN_LENGTH = 32 * 32;    // specific for 32-bit graphics mode
    const uint32_t c_palette = WK_f_saddr + PATTERN_LENGTH;
    uint16_t col_index = getAtariBE16(addrOffset68k + wrkstn + WK_l_color);
    uint32_t fg_col = getAtariBE32(addrOffset68k + wrkstn + c_palette + (col_index << 2));
    uint32_t bg_col = 0xffffffff;       // full white
    uint16_t l_lastpix = getAtariBE16(addrOffset68k + wrkstn + WK_l_lastpix);

    uint32_t dst_bitmap;
    uint16_t dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_width);
    if (dst_bitmap_width_bytes == 0)
    {
        // screen (host-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + _v_bas_ad);
        dst_bitmap_width_bytes = getAtariBE16(addrOffset68k + BYTES_LIN);
    }
    else
    {
        // offscreen bitmap (big-endian)

        dst_bitmap = getAtariBE32(addrOffset68k + wrkstn + WK_bitmap_addr);
    }

    //DebugWarning2("() - 0x%08x[%u %u] up to [%u %u] mode %u, pat 0x%04x, col 0x%08x", dst_bitmap, x, y1, x, y2, wmode, pattern, fg_col);

    /*
    * Distinguish screen and offscreen buffer
    */

    uint8_t *pl;
    bool bVideo = (dst_bitmap >= addr68kVideo);
    if (bVideo)
    {
        dst_bitmap -= addr68kVideo;
        pl = hostVideoAddr + dst_bitmap + y1 * dst_bitmap_width_bytes + (x1 << 2);   // line pointer in bytes
    }
    else
    {
        pl = addrOffset68k + dst_bitmap + y1 * dst_bitmap_width_bytes + (x1 << 2);   // line pointer in bytes
        fg_col = htobe32(fg_col);     // offscreen bitmap is organised as big endian
    }

    /*
    * write-mode simplifications
    */

    if (wr_mode == 3)
    {
        pattern = ~pattern;
        wr_mode = 1;
    }

    if ((wr_mode == 1) && (pattern == 0xffff))
    {
        wr_mode = 0;      // transparent and all bits set is solid
    }

    /*
    * We always go from left to right.
    * Distinguish between going up or down.
    */

    if (x2 < x1)
    {
        return;
    }
    unsigned w = x2 - x1;   // in fact width minus one
    int stride_bytes;

    unsigned h;
    if (y2 >= y1)
    {
        // go down
        stride_bytes = dst_bitmap_width_bytes;
        h = y2 - y1;   // in fact height minus one
    }
    else
    {
        // go up
        h = y1 - y2;
        stride_bytes = -dst_bitmap_width_bytes;
    }

    /*
    * Distinguish angle: Do we mostly go horizontally or vertically?
    */

    if (w >= h)
    {
        /*
        * main direction is horizontal: w
        */

        if (l_lastpix)
        {
            if (w == 0)
            {
                return;
            }
            w--;            // omit last pixel
        }

        int e = -w;
        int xa = h + h;
        int ya = -(w + w);

        if ((wr_mode == 0) && (pattern == 0xffff))
        {
            //
            // solid line, no pattern, main direction horizontal
            //

            uint32_t *ppixel = (uint32_t *) pl;
            w++;
            while(w)
            {
                *ppixel++ = fg_col;
                e += xa;
                if (e >= 0)
                {
                    e += ya;
                    ppixel += (stride_bytes >> 2);  // one line up or down
                }

                w--;
            }
        }
        else
        {
            //
            // non-solid line, main direction horizontal
            //

            // rotate-left pattern by (x1 & 15)
            unsigned n = x1 & 15;
            pattern = (pattern << n) | (pattern >> (16 - n));

            uint32_t *ppixel = (uint32_t *) pl;
            w++;
            while(w)
            {
                bool set = pattern & 0x8000;

                switch(wr_mode)
                {
                    // replace mode
                    case 0:
                        *ppixel = (set) ? fg_col : bg_col;
                        break;

                    // transparent mode
                    case 1:
                        if (set)
                        {
                            *ppixel = fg_col;
                        }
                        break;

                    // invert mode
                    case 2:
                        if (set)
                        {
                            *ppixel = ~*ppixel;
                        }
                        break;
                }

                ppixel++;
                e += xa;
                if (e >= 0)
                {
                    e += ya;
                    ppixel += (stride_bytes >> 2);  // one line up or down
                }

                pattern = (pattern << 1) | (pattern >> (16 - 1));       // next pattern column
                w--;
            }
        }
    }
    else
    {
        /*
        * main direction is vertical: h
        */

        if (l_lastpix)
        {
            if (h == 0)
            {
                return;
            }
            h--;            // omit last pixel
        }

        int e = -h;
        int xa = -(h + h);
        int ya = w + w;

        if ((wr_mode == 0) && (pattern == 0xffff))
        {
            //
            // solid line, no pattern, main direction vertical
            //

            uint32_t *ppixel = (uint32_t *) pl;
            h++;
            while(h)
            {
                *ppixel = fg_col;
                ppixel += (stride_bytes >> 2);  // one line up or down
                e += ya;
                if (e >= 0)
                {
                    e += xa;
                    ppixel++;  // one column right
                }

                h--;
            }
        }
        else
        {
            //
            // non-solid line, main direction vertical
            //

            // rotate-left pattern by (x1 & 15)
            unsigned n = x1 & 15;
            pattern = (pattern << n) | (pattern >> (16 - n));

            uint32_t *ppixel = (uint32_t *) pl;
            h++;
            while(h)
            {
                bool set = pattern & 0x8000;

                switch(wr_mode)
                {
                    // replace mode
                    case 0:
                        *ppixel = (set) ? fg_col : bg_col;
                        break;

                    // transparent mode
                    case 1:
                        if (set)
                        {
                            *ppixel = fg_col;
                        }
                        break;

                    // invert mode
                    case 2:
                        if (set)
                        {
                            *ppixel = ~*ppixel;
                        }
                        break;
                }

                ppixel += (stride_bytes >> 2);  // one line up or down
                e += ya;
                if (e >= 0)
                {
                    e += xa;
                    ppixel++;  // one column right
                }

                pattern = (pattern << 1) | (pattern >> (16 - 1));       // next pattern column
                h--;
            }
        }
    }

    if (bVideo)
    {
        atomic_store(&gbAtariVideoBufChanged, true);
    }
}


/** **********************************************************************************************
 *
 * @brief Transform image from packed-pixel to separate monochrome planes
 *
 * @param[in] psrc          source image in packed-pixel format (word, halfword, byte, halfbyte)
 * @param[out] pdst         destination image, nplanes subsequent monochrome images
 * @param[in] stride_mono   number of bytes per line in monochrome image plane
 * @param[in] h             image height
 * @param[in] nplanes       number of resulting monochrome images
 *
 ************************************************************************************************/
void CHostVDI::transform_pp2s
(
    const uint8_t *psrc,
    uint8_t *pdst,
    unsigned stride_mono,
    unsigned w,
    unsigned h,
    unsigned nplanes
)
{
    stride_mono *= h;     // plane stride
    uint8_t *dst_linep = pdst;
    const uint8_t *src_linep = psrc;

    if (nplanes == 1)
    {
        memcpy(pdst, psrc, stride_mono * nplanes);
        return;
    }

    while(h > 0)
    {
        unsigned fracpixel;     // for 4-bit packed

        for (unsigned x = 0; x < w; x += 16)
        {
            // clear 16 destination pixels
            uint8_t *p = dst_linep;
            for (int dy = nplanes; dy > 0; dy--)
            {
                *((uint16_t *) p) = 0;
                //printf("dst[plane %d, rel %ld] = 0\n", nplanes - dy, p - pdst);
                p += stride_mono;
            }

            // loop over 16 source pixels, dst mask 0x8000, 0x4000, ..., 0x0001
            uint16_t dst_mask = 0x8000;
            fracpixel = 0;      // counter for multiple pixels per byte
            do
            {
                //
                // get source pixel and advance source pointer
                //

                uint32_t pixel;
                if (nplanes > 16)
                {
                    // 32-bit pixels can hold 17..32 planes
                    // FWR MVDI treats 32-bit as little-endian

                    pixel = le32toh(*((const uint32_t *) src_linep));
                    src_linep += 4;
                }
                else
                if (nplanes > 8)
                {
                    // 16-bit pixels can hold 9..16 planes
                    // FWR MVDI treats 16-bit as big-endian

                    pixel = be16toh(*((const uint16_t *) src_linep));
                    src_linep += 2;
                }
                else
                if (nplanes > 4)
                {
                    // 8-bit pixels can hold 5..8 planes

                    pixel = *((const uint8_t *) src_linep);
                    src_linep += 1;
                }
                else
                {
                    // two 4-bit pixels share one byte, if packed

                    if (!fracpixel)
                    {
                        // even pixels in upper halfbyte
                        pixel = *((const uint8_t *) src_linep);
                        pixel >>= 4;
                    }
                    else
                    {
                        // odd pixels in lower halfbyte
                        pixel = *((const uint8_t *) src_linep);
                        pixel &= 15;
                        src_linep += 1;
                    }

                    fracpixel = ~fracpixel;
                }

                //
                // loop over nplanes
                // set destination bits, same bit for each monochrome layer
                //

                uint32_t curr_srcmask = 1;      // bit 0 to plane 0, bit 1 to plane 1 etc.
                uint8_t *p = dst_linep;
                uint16_t h_dst_mask = htobe16(dst_mask);
                for (int dy = nplanes; dy > 0; dy--)
                {
                    if (pixel & curr_srcmask)
                    {
                        *((uint16_t *) p) |= h_dst_mask;
                        //printf("dst[plane %d, rel %ld] |= 0x%04x\n", nplanes - dy, p - pdst, h_dst_mask);
                    }

                    p += stride_mono;
                    curr_srcmask <<= 1;
                }

                dst_mask >>= 1;
            }
            while(dst_mask > 0);

            dst_linep += 2; // next 16 pixels, this might also proceed to next line
        }

        h--;
    }
}


/** **********************************************************************************************
 *
 * @brief Transform image from separate monochrome planes to packed-pixel
 *
 * @param[in]  psrc          source image in packed-pixel format (word, halfword, byte, halfbyte)
 * @param[out] pdst          destination image, nplanes subsequent monochrome images
 * @param[in]  stride_mono   number of bytes per line in monochrome image plane
 * @param[in]  h             image height
 * @param[in]  nplanes       number of resulting monochrome images
 *
 ************************************************************************************************/
void CHostVDI::transform_s2pp
(
    const uint8_t *psrc,
    uint8_t *pdst,
    unsigned stride_mono,
    unsigned w,
    unsigned h,
    unsigned nplanes
)
{
    stride_mono *= h;     // plane stride
    uint8_t *colour_linep = pdst;
    const uint8_t *mono_linep = psrc;

    if (nplanes == 1)
    {
        memcpy(pdst, psrc, stride_mono * nplanes);
        return;
    }

    while(h > 0)
    {
        for (unsigned x = 0; x < w; x += 16)
        {

            // Handle 16 pixels, these are 16 16-bit values in standard format (source).
            // According to GEM_0174.pdf (VDI), the width must be a multiple of 16.
            // In case of e.g. w = 14, we could store the two rightmost columns to
            // zero, but MVDI does not do so.

            uint16_t mono_mask = 0x8000;        // leftmost pixel
            unsigned fracpixel = 0;             // counter for multiple pixels per byte
            while (mono_mask)       // runs 16 times
            {
                uint32_t colour_mask = 1;
                uint32_t pixel = 0;

                // get 16 monochrome pixels
                const uint8_t *p = mono_linep;
                for (int dy = nplanes; dy > 0; dy--)
                {
                    uint16_t mono = be16toh(*((uint16_t *) p));
                    if (mono & mono_mask)
                    {
                        pixel |= colour_mask;
                    }

                    colour_mask <<= 1;       // next colour plane
                    p += stride_mono;       // next mono plane
                }

                //
                // store destination pixel
                //

                if (nplanes > 16)
                {
                    // 32-bit pixels can hold 17..32 planes
                    // FWR MVDI treats 32-bit as little-endian

                    *((uint32_t *) colour_linep) = htole32(pixel);
                    colour_linep += 4;
                }
                else
                if (nplanes > 8)
                {
                    // 16-bit pixels can hold 9..16 planes
                    // FWR MVDI treats 16-bit as big-endian

                    *((uint16_t *) colour_linep) = htobe16(pixel);
                    colour_linep += 2;
                }
                else
                if (nplanes > 4)
                {
                    // 8-bit pixels can hold 5..8 planes

                    *((uint8_t *) colour_linep) = pixel;
                    colour_linep += 1;
                }
                else
                {
                    // two 4-bit pixels share one byte, if packed

                    if (!fracpixel)
                    {
                        // even pixels in upper halfbyte
                        *((uint8_t *) colour_linep) = pixel << 4;
                    }
                    else
                    {
                        // odd pixels in lower halfbyte
                        pixel &= 15;
                        *((uint8_t *) colour_linep) |= pixel;
                        colour_linep += 1;
                    }

                    fracpixel = ~fracpixel;
                }

                //
                //  and advance source bit to next pixel in 16-pixel block
                //

                mono_mask >>= 1;
            }

            //
            //  and advance source halfword (2 bytes, 16-bit)
            //

            mono_linep += 2;     // 2 bytes, 16 pixel in mono image
        }

        h--;
    }
}



/** **********************************************************************************************
 *
 * @brief Inplace transform image from packed-pixel to separate monochrome planes
 *
 * @param[in,out] psrc_dst  source image in packed-pixel format (word, halfword, byte, halfbyte)
 *                          destination image, nplanes subsequent monochrome images
 * @param[in] stride_mono   number of bytes per line in monochrome image plane
 * @param[in] h             image height
 * @param[in] nplanes       number of resulting monochrome images
 *
 ************************************************************************************************/
void CHostVDI::transform_pp2s_inplace
(
    uint8_t *psrc_dst,
    unsigned stride_mono,
    unsigned w,
    unsigned h,
    unsigned nplanes
)
{
    /*
    * Possible inplace strategy:
    *
    * Colour conversion loop:
    *
    * 1. Copy 16 colour pixels (8..64 bytes, dependent from colour mode) to buffer
    * 2. Generate <nplanes> 16-bit mono values at same position
    * 3. advance to next 16 colour pixels
    *
    * Rearrangement loop:
    *
    * 1. Copy <nplanes-1> 16-bit mono values to buffer.
    * 2. Run <nplanes-1> memmove operations to make space at the repective plane positions
    * 3. Copy <nplanes-1> buffered mono values to their final positions.
    * 4. Advance two bytes to next mono value and copy <nplanes-1> 16-bit mono values to buffer.
    * 5. Run memmove operations to make space in the needed positions, but make sure that the
    *    already stored mono values are not touched.
    * 6. Loop to step 4.
    * 5a./3a. Or find a way to copy the mono values not to their final position, but to a
    *    position that will be the final one after all subsequent memmove operations.
    */

    if (nplanes == 1)
    {
        return;     // nothing to do
    }

    // For now, we use a brute-force implementation

    unsigned buflen = stride_mono * h * nplanes;
    void *buffer = malloc(buflen);
//    memcpy(buffer, psrc_dst, buflen);
    transform_pp2s(psrc_dst, (uint8_t *) buffer, stride_mono, w, h, nplanes);
    memcpy(psrc_dst, buffer, buflen);
    free(buffer);
}


/** **********************************************************************************************
 *
 * @brief Inplace transform image from separate monochrome planes to packed-pixel
 *
 * @param[in,out] psrc_dst  source image in packed-pixel format (word, halfword, byte, halfbyte)
 *                          destination image, nplanes subsequent monochrome images
 * @param[in] stride_mono   number of bytes per line in monochrome image plane
 * @param[in] h             image height
 * @param[in] nplanes       number of resulting monochrome images
 *
 ************************************************************************************************/
void CHostVDI::transform_s2pp_inplace
(
    uint8_t *psrc_dst,
    unsigned stride_mono,
    unsigned w,
    unsigned h,
    unsigned nplanes
)
{
    /*
    * Possible inplace strategy:
    *
    * 1. Copy <nplanes> 16-bit mono values to buffer (byte-distance is stride_mono)
    * 2. Run <nplanes-1> memmove operations to make space for 16 colour pixels.
    * 3. Generate 16 colour pixels from the mono values store in buffer.
    * 4. Reduce stride_mono by two bytes, because the remaining mono image has been shrunken.
    * 3. Advance to next 16 colour pixels
    */

    if (nplanes == 1)
    {
        return;     // nothing to do
    }

    // For now, we use a brute-force implementation

    unsigned buflen = stride_mono * h * nplanes;
    void *buffer = malloc(buflen);
    memcpy(buffer, psrc_dst, buflen);
    transform_s2pp(psrc_dst, (uint8_t *) buffer, stride_mono, w, h, nplanes);
    memcpy(psrc_dst, buffer, buflen);
    free(buffer);
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI transforms bitmaps via vr_trnfm
 *
 * @param[in] r                 CPU data and address registers
 * @param[in] addrOffset68k     host address of 68k memory
 *
 ************************************************************************************************/
void CHostVDI::transform(uint32_t *r, uint8_t *addrOffset68k)
{
    uint32_t srcMFDB = r[8 + 2];
    uint32_t dstMFDB = r[8 + 1];
    uint32_t wrkstn = r[8 + 6];
    uint16_t bitmap_flags = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_flags);

    const MFDB *pSrcMFDB = (const MFDB *) (addrOffset68k + srcMFDB);
    uint8_t *pSrcData = addrOffset68k + be32toh(pSrcMFDB->fd_addr);
    uint16_t fd_w = be16toh(pSrcMFDB->fd_w);
    uint16_t fd_h = be16toh(pSrcMFDB->fd_h);
    uint16_t fd_wdwidth = be16toh(pSrcMFDB->fd_wdwidth);
    uint16_t fd_stand = be16toh(pSrcMFDB->fd_stand);
    uint16_t fd_nplanes = be16toh(pSrcMFDB->fd_nplanes);

    MFDB *pDstMFDB = (MFDB *) (addrOffset68k + dstMFDB);
    uint8_t *pDstData = addrOffset68k + be32toh(pDstMFDB->fd_addr);

    bool inplace = (pSrcData == pDstData);

    DebugWarning("() - bitmap flags = 0x%04x (-> %s-endian)", bitmap_flags, (bitmap_flags & 0x0080) ? "big" : "little");
    (void) bitmap_flags;

    DebugInfo2("() - 0x%08x[%u %u x %u] %s -> 0x%08x %s %s",
                         srcMFDB, fd_w, fd_h, fd_nplanes, fd_stand ? "stand" : "spec",
                         dstMFDB, fd_stand ? "spec" : "stand",
                        (srcMFDB == dstMFDB) ? "inplace" : "not-inplace");

    if ((fd_nplanes > 32) || (fd_nplanes == 0))
    {
        DebugWarning2("() - source nplanes = %u is invalid", fd_nplanes);
        return;
    }

    uint32_t stride_mono = ((uint32_t) fd_wdwidth) << 1;

    if (fd_stand)
    {
        // standard -> device-specific transformation

        if (inplace)
        {
            transform_s2pp_inplace(pSrcData, stride_mono, fd_w, fd_h, fd_nplanes);
        }
        else
        {
            transform_s2pp(pSrcData, pDstData, stride_mono, fd_w, fd_h, fd_nplanes);
        }
        pDstMFDB->fd_stand = 0;
    }
    else
    {
        // device-specific -> standard transformation

        if (inplace)
        {
            transform_pp2s_inplace(pSrcData, stride_mono, fd_w, fd_h, fd_nplanes);
        }
        else
        {
            transform_pp2s(pSrcData, pDstData, stride_mono, fd_w, fd_h, fd_nplanes);
        }
        pDstMFDB->fd_stand = htobe16(1);
    }

    // This is not done my MVDI, however
    pDstMFDB->fd_w = pSrcMFDB->fd_w;
    pDstMFDB->fd_h = pSrcMFDB->fd_h;
    pDstMFDB->fd_wdwidth = pSrcMFDB->fd_wdwidth;
    pDstMFDB->fd_nplanes = pSrcMFDB->fd_nplanes;

    (void) wrkstn;
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: VDI call
 *
 * @param[in] params            parameter block (here unused)
 * @param[in] addrOffset68k     host address of 68k memory
 *
 * @return return value is ignored
 *
 ************************************************************************************************/
uint32_t CHostVDI::AtariVdi(uint32_t params, uint8_t *addrOffset68k)
{
    (void) params;
    uint32_t *r = m68k_get_regs_da();
    const int32_t *sp = (int32_t *) (addrOffset68k + r[8 + 7]);
    int32_t fn = be32toh(sp[0]);
    //DebugWarning2("(%u)", fn);      // function number on stack
    //return 0;

    switch (fn)
    {
        case 1:
            fbox_solid32(r, addrOffset68k);     // TODO: deprecated, using fbox32()
            break;

        case 2:
            bitblt_expand32(r, addrOffset68k);
            break;

        case 3:
            bitblt_solid32(r, addrOffset68k);
            break;

        case 4:
            hline32(r, addrOffset68k);
            break;

        case 5:
            vline32(r, addrOffset68k);
            break;

        case 6:
            fbox32(r, addrOffset68k);
            break;

        case 7:
            fline32(r, addrOffset68k);
            break;

        case 8:
            line32(r, addrOffset68k);
            break;

        case 9:
            transform(r, addrOffset68k);
            break;

        case -1:
            #if defined(M68K_TRACE)
            {
            uint32_t wrkstn  = r[8 + 6];
            uint16_t bitmap_off_x = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_off_x);
            uint16_t bitmap_off_y = getAtariBE16(addrOffset68k + wrkstn + WK_bitmap_off_y);
            printf("set BP here");
            }
            m68k_continuous_trace = 1;
            #endif
            break;

        case -2:
            #if defined(M68K_TRACE)
            m68k_continuous_trace = 0;
            #endif
            break;

        default:
            DebugWarning2("(%d)", fn);      // function number on stack
            break;
    }

    return 0;
}
