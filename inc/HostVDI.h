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

#include "config.h"
// system header files
#include <pthread.h>
// program header files
#include "osd_cpu.h"


class CHostVDI
{
   public:

    static int init();
    static void exit();
    static uint32_t AtariVdi(uint32_t params, uint8_t *addrOffset68k);

  private:
    static void fbox_solid32(uint32_t *r, uint8_t *addrOffset68k);
    static void bitblt_expand32(uint32_t *r, uint8_t *addrOffset68k);
    static void bitblt_solid32(uint32_t *r, uint8_t *addrOffset68k);
    static void line32(uint32_t *r, uint8_t *addrOffset68k);
    static void fline32(uint32_t *r, uint8_t *addrOffset68k);
    static void hline32(uint32_t *r, uint8_t *addrOffset68k);
    static void vline32(uint32_t *r, uint8_t *addrOffset68k);
    static void fbox32(uint32_t *r, uint8_t *addrOffset68k);
    static void transform_pp2s(const uint8_t *psrc, uint8_t *pdst,
                               unsigned stride_mono,
                               unsigned w, unsigned h, unsigned nplanes);
    static void transform_s2pp(const uint8_t *psrc, uint8_t *pdst,
                               unsigned stride_mono,
                               unsigned w, unsigned h, unsigned nplanes);
    static void transform_pp2s_inplace(uint8_t *psrc_dst,
                               unsigned stride_mono,
                               unsigned w, unsigned h, unsigned nplanes);
    static void transform_s2pp_inplace(uint8_t *psrc_dst,
                               unsigned stride_mono,
                               unsigned w, unsigned h, unsigned nplanes);
    static void transform(uint32_t *r, uint8_t *addrOffset68k);
};
