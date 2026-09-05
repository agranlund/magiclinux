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
* Manages all emulation specific variables that are accessed from outside the emulator
*
*/

#include <stdint.h>

#if defined(__cplusplus)
#include <atomic>
extern std::atomic_bool gbAtariVideoBufChanged;
extern bool gbAtariVideoRamHostEndian;  // true: video RAM is stored in host endian-mode
#endif

// global variables
extern uint8_t *mem68k;                 // host pointer to memory block used by emulator
extern uint32_t mem68kSize;             // complete address range for 68k emulator, but without video memory
extern uint32_t memVideo68kSize;        // size of emulated video memory, including padding, i.e. 32768 instead of 32000
extern uint32_t memVideo68kSizeVisible; // size of emulated video memory, without padding, visible part
extern uint8_t *addrOpcodeROM;
extern uint32_t addr68kVideo;           // start of 68k video memory (68k address)
extern uint32_t addr68kVideoEnd;        // end of 68k video memory (68k address)
extern uint32_t addrOsRomStart;         // beginning of optionally write-protected memory area (68k address)
extern uint32_t addrOsRomEnd;           // end of write-protected memory area (68k address)

extern uint8_t *hostVideoAddr;          // start of host video memory (host address)
extern volatile unsigned char sExitImmediately;     // m68kcpu.c

extern void *host_callback_jump_table[];    // pointers to functions (68k callbacks to host functions)
extern void *host_callback_object_table[];  // pointers to objects (68k callbacks to host methods)


// global functions
#if defined(__cplusplus)
extern "C" {
#endif
extern int m68k_get_super();
extern unsigned m68k_get_pc();
extern uint32_t *m68k_get_regs_da();    // get register table, index 0..7: Dx, index 8..15: Ax
extern const char *exception68k_to_name(uint32_t addr);
extern const char *get_dbg_timestamp();
extern void print_app(uint32_t addr68k);
#if defined(__cplusplus)
}
#endif

/*
* debugging stuff
*/

#ifndef NDEBUG
//#define M68K_BREAKPOINTS   4            // for debugging 68k code
//#define M68K_PASSPOINTS      4            // for debugging 68k code
//#define M68K_WRITE_WATCHES 8            // for debugging 68k code
//#define M68K_TRACE  256


#if defined(M68K_TRACE)
#define M68K_TRACE_OS 0             // 0: only trace outside OS
extern int m68k_continuous_trace;
extern uint32_t m68k_trace[M68K_TRACE][8];
#if defined(__cplusplus)
extern "C" {
#endif
extern void m68k_trace_print(uint32_t pc_offset);     // use Linux command tac to reverse output!
#if defined(__cplusplus)
}
#endif
#endif

#if defined(M68K_BREAKPOINTS)
extern uint32_t m68k_breakpoints[M68K_BREAKPOINTS][2];      //  68k address and range, usually 0
#endif

#if defined(M68K_PASSPOINTS)
struct m68k_passpoint_t
{
    uint32_t pc;
    uint32_t range;
    const char *name;
};
extern struct m68k_passpoint_t m68k_passpoints[M68K_PASSPOINTS];
#define M68K_PASSPOINTS_MAX_MESSAGES 999999
#endif

#if defined(M68K_WRITE_WATCHES)
extern uint32_t m68k_write_watches[M68K_WRITE_WATCHES];
#endif

extern int do_not_interrupt_68k;        // for debugging

#if defined(__cplusplus)
extern "C" {
#endif
extern void int68k_enable(int enable); // disable interrupts, essential for debugging
#if defined(__cplusplus)
}
#endif
#endif      // NDEBUG
