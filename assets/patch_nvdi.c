/*
 * Copyright (C) 2025 Andreas Kromke, andreas.kromke@gmail.com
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
* Patch NVDI.PRG, version 5.03, file size 320850, to no longer handle VT52.
* Reads NVDI.PRG and writes NVDI_PAT.PRG in the current directory.
*
* Usage (typical):
*
*  gcc -o/tmp/patch_nvdi patch_nvdi.c
*  cd ~/Documents/MAGIC_C/AUTO
*  /tmp/patch_nvdi
*
* Do not forget to change your C:\AUTO\AUTOEXEC.BAT to run NVDI_PAT.PRG
* instead of NVDI.PRG!
*
* Technical background:
*  In MagicOnLinux, NVDI does not load its NFM*.SYS drivers, for unknown
*  reason. Instead, graphics output is shared among the NVDI kernel
*  and the respective MVDI driver, e.g. MFM16M.SYS. Due to incompatibilities,
*  this leads to conflicts inside the VT52 emulation.
*  Usually the malfunctions do not occur in TOS programs, because these are
*  redirected to GEM, via VT52.PRG, but e.g. in the MagiC task manager or
*  if VT52.PRG has been deactivated.
*  The malfunctions in detail:
*    1. In modes 16 colours (packed) and 256 colours, the output is unreadable,
*       only strange pixel patterns. Reason: NVDI takes character output,
*       but cannot handle these graphic modes.
*    2. In modes 32k and 16M colours, the cursor has double width and is
*       green or magenta. This happens both when switching the cursor on/off and
*       during cursor blink. Reason: NVDI takes cursor draw and cursor on/off,
*       but cannot handle these graphic modes.
*
*/

#include <stdio.h>
#include <string.h>

const char *infile = "NVDI.PRG";
const char *outfile = "NVDI_PAT.PRG";
#define filesize 320850

// disable handling of xbios Cursconf()
const unsigned pos1 = 0x44ed6;
#define len1 1
const unsigned char block1[2][len1] = {{0x62}, {0x60}};

// disable handling of VBL interrupt, for cursor blink
const unsigned pos2 = 0x39bdc;
#define len2 8
const unsigned char block2[2][len2] = {{0x21, 0xfc, 0x00, 0x04, 0x51, 0x10, 0x00, 0x70},
                                       {0x20, 0x39, 0x00, 0x04, 0x51, 0x10, 0x4e, 0x71}};

// disable handling of conout and raw_conout via vectors 0x586 and 0x592
const unsigned pos3 = 0x44cc6;
#define len3 16
const unsigned char block3[2][len3] = {{0x21, 0xfc, 0x00, 0x04, 0x50, 0x30, 0x05, 0x86, 0x21, 0xfc, 0x00, 0x04, 0x4f, 0xfe, 0x05, 0x92},
                                       {0x20, 0x39, 0x00, 0x04, 0x50, 0x30, 0x4e, 0x71, 0x20, 0x39, 0x00, 0x04, 0x4f, 0xfe, 0x4e, 0x71}};

unsigned char buf[filesize + 1];

int main()
{
    FILE *in = fopen(infile, "rb");
    if (in == NULL)
    {
        puts("cannot open input file");
        return -1;
    }
    if (filesize != fread(buf, 1, filesize + 1, in))
    {
        fclose(in);
        puts("file size mismatch");
        return -2;
    }
    fclose(in);

    if (memcmp((buf + pos1), block1[0], len1) ||
        memcmp((buf + pos2), block2[0], len2) ||
        memcmp((buf + pos3), block3[0], len3))
    {
        puts("content mismatch");
        return -1;
    }

    memcpy((buf + pos1), block1[1], len1);
    memcpy((buf + pos2), block2[1], len2);
    memcpy((buf + pos3), block3[1], len3);

    FILE *out = fopen(outfile, "wb");
    if (out == NULL)
    {
        puts("cannot open output file");
        return -1;
    }

    (void) fwrite(buf, 1, filesize, out);
    fclose(out);
    return 0;
}
