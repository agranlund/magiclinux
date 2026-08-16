/*
 * Copyright (C) 1990-2025 Andreas Kromke, andreas.kromke@gmail.com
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
**
** This is the host part of Host XFS for MagiCLinux
**
** (C) Andreas Kromke 1994-2025
**
**
** Data transfer structures:
**   ataridos       contains the host part of the file system (XFS)
**   macdev         contains the host part of the file driver (MX_FD)
**
*/

#include "config.h"
#include "Globals.h"

#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <assert.h>
#include <utime.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include "Debug.h"
#include "HostXFS.h"
#include "Atari.h"
#include "emulation_globals.h"
#include "conversion.h"
#include "gui.h"


#ifdef __APPLE__

// macOS uses st_mtimespec instead of st_mtim
#define st_mtim st_mtimespec
#define st_atim st_atimespec
#define st_ctim st_ctimespec
// AT_EMPTY_PATH is not available on macOS
#ifndef AT_EMPTY_PATH
#define AT_EMPTY_PATH 0
#endif
// RENAME_NOREPLACE is not available on macOS
#ifndef RENAME_NOREPLACE
#define RENAME_NOREPLACE (1 << 0)
#endif
// macOS uses S_IWRITE instead of __S_IWRITE
#ifndef __S_IWRITE
#define __S_IWRITE S_IWRITE
#endif

// macOS doesn't have renameat2, so we provide a simple wrapper
static int renameat2(int olddirfd, const char *oldpath, int newdirfd, const char *newpath, unsigned int flags)
{
    if (flags & RENAME_NOREPLACE)
    {
        // Check if destination exists
        struct stat st;
        if (fstatat(newdirfd, newpath, &st, 0) == 0)
        {
            errno = EEXIST;
            return -1;
        }
    }
    return renameat(olddirfd, oldpath, newdirfd, newpath);
}

#endif  // defined __APPLE__


#if !defined(_DEBUG_XFS)
 #undef DebugInfo
 #define DebugInfo(...)
 #undef DebugInfo2
 #define DebugInfo2(...)
#endif

#if defined(_DEBUG)
//#define DEBUG_VERBOSE
#endif

#define EOS '\0'

#if DEBUG_68K_EMU
// mechanism to get load address of a program
static int trigger = 0;
#define ATARI_PRG_TO_TRACE "PD.PRG"
short trigger_refnum;
//int m68k_trace_trigger = 0;
char *trigger_ProcessStartAddr = 0;
unsigned trigger_ProcessFileLen = 0;
extern void _DumpAtariMem(const char *filename);
#endif


/** **********************************************************************************************
 *
 * @brief Constructor
 *
 ************************************************************************************************/
CHostXFS::CHostXFS()
{
    // check, if host descriptor fits internal MagiC memory block of 100 bytes
    assert(sizeof(IMB) == 100);
    assert(sizeof(HOST_DIRHANDLE) <= sizeof(IMB));
}


/** **********************************************************************************************
 *
 * @brief Destructor
 *
 ************************************************************************************************/
CHostXFS::~CHostXFS()
{
}


#ifdef DEBUG_VERBOSE
/** **********************************************************************************************
 *
 * @brief Debug helper
 *
 ************************************************************************************************/
static void __dump(const unsigned char *p, int len)
{
//    char buf[256];

    while (len >= 4)
    {
        DebugInfo(" mem = %02x %02x %02x %02x", p[0], p[1], p[2], p[3]);
        p += 4;
        len -= 4;
    }

    while (len)
    {
        DebugInfo(" mem = %02x", p[0]);
        p += 1;
        len -= 1;
    }
}
#endif


/** **********************************************************************************************
 *
 * @brief Initialisation
 *
 ************************************************************************************************/
int CHostXFS::init()
{
    xfs_drvbits = 0;
    for (int i = 0; i < NDRIVES; i++)
    {
        drv_host_path[i] = nullptr;    // invalid
    }
    HostHandles::init();
    return 0;
}


/** **********************************************************************************************
 *
 * @brief De-Initialisation
 *
 ************************************************************************************************/
void CHostXFS::exit()
{
    HostHandles::exit();
}


/** **********************************************************************************************
 *
 * @brief Converts host filename to 8+3 for GEMDOS
 *
 * @param[in]  fname            input filename (host or Atari)
 * @param[out] dosname          8+3 GEMDOS filename, zero terminated
 * @param[in]  upperCase        true: convert to 8+3 uppercase, false: convert to 8+3
 * @param[in]  to_atari_charset true: convert host charset (UTF-8) to Atari charset
 *
 * @return true: filename was shortened
 *
 * @note Characters ' ' and '\' are skipped
 *
 * @note If to_atari_charset is true, the fname is in utf-8, otherwise in Atari format.
 *
 ************************************************************************************************/
bool CHostXFS::nameto_8_3
(
    const char *fname,
    unsigned char *dosname,
    bool upperCase,
    bool to_atari_charset
)
{
    // special case "." and ".."

    if (fname[0] == '.')
    {
        if (fname[1] == '\0')
        {
            *dosname++ = '.';
            *dosname = '\0';
            return false;
        }

        if ((fname[1] == '.') && (fname[2] == '\0'))
        {
            *dosname++ = '.';
            *dosname++ = '.';
            *dosname = '\0';
            return false;
        }
    }

    bool truncated = false;

    // convert up to 8 characters for filename
    int i = 0;
    while ((i < 8) && (*fname) && (*fname != '.'))
    {
        if ((*fname == ' ') || (*fname == '\\'))
        {
            fname++;
            continue;
        }

        unsigned char c;
        if (to_atari_charset)
        {
            // utf-8 -> Atari
            unsigned len = CConversion::charHost2Atari(fname, &c);
            fname += len;
        }
        else
        {
            // host_fname is already in Atari character set
            c = *fname++;
        }

        if (upperCase)
        {
            c = CConversion::charAtari2UpperCase(c);
        }
        *dosname++ = c;
        i++;
    }

    while ((*fname) && (*fname != '.'))
    {
        fname++;        // skip everything before '.'
        truncated = true;
    }
    if (*fname == '.')
    {
        fname++;        // skip '.'
    }
    *dosname++ = '.';        // insert '.' into DOS filename

    // convert up to 3 characters for filename extension
    i = 0;
    while ((i < 3) && (*fname) && (*fname != '.'))
    {
        if ((*fname == ' ') || (*fname == '\\'))
        {
            fname++;
            continue;
        }

        unsigned char c;
        if (to_atari_charset)
        {
            // utf-8 -> Atari
            unsigned len = CConversion::charHost2Atari(fname, &c);
            fname += len;
        }
        else
        {
            // host_fname is already in Atari character set
            c = *fname++;
        }

        if (upperCase)
        {
            c = CConversion::charAtari2UpperCase(c);
        }
        *dosname++ = c;
        i++;
    }

    if (dosname[-1] == '.')        // trailing '.'
        dosname[-1] = EOS;        //   remove
    else
        *dosname = EOS;

    if (*fname)
        truncated = true;

    return truncated;
}


/** **********************************************************************************************
 *
 * @brief [static] Get host path from directory fd
 *
 * @param[in] dir_fd    host directory file descriptor
 * @param[in] pathbuf   buffer for host path
 * @param[in] bufsiz    buffer size, including end-of-string
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::hostFd2Path(int dir_fd, char *pathbuf, uint16_t bufsiz)
{
#if defined(__APPLE__)
    char pathbuf_max[PATH_MAX];
    if (fcntl(dir_fd, F_GETPATH, pathbuf_max) == -1)
    {
        DebugWarning2("() : fcntl(F_GETPATH) failed");
        return EINTRN;
    }
    if (strlen(pathbuf_max) + 1 > bufsiz)
    {
        DebugError2("() : path buffer overflow");
        return ERANGE;
    }
    strcpy(pathbuf, pathbuf_max);
#else
    char pathname[32];
    sprintf(pathname, "/proc/self/fd/%u", dir_fd);
    ssize_t size = readlink(pathname, pathbuf, bufsiz - 1);     // leave one byte for end-of-string
    if (size < 0)
    {
        DebugWarning2("() : readlink() -> %s", strerror(errno));
        return EINTRN;
    }
    pathbuf[size] = '\0';   // necessary
#endif

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief [static] Convert Atari filename to host filename, including path separator
 *
 * @param[in]   src         Atari filename
 * @param[in]   upperCase   convert to uppercase, for 8+3 drives
 * @param[out]  dst         buffer for host filename
 * @param[in]   bufsiz      buffer size, including end-of-string.
 *
 * @return -1 on overflow, otherwise zero
 *
 ************************************************************************************************/
int CHostXFS::atariFnameToHostFname(const unsigned char *src, bool upperCase, char *dst, unsigned bufsiz)
{
    char *buf_start = dst;
    // leave space for end-of-string and four-byte utf-8 character
    while (*src && (dst < buf_start + bufsiz - 5))
    {
        if (*src == '\\')
        {
            src++;
            *dst++ = '/';
        }
        else
        {
            // Atari -> utf-8
            char c = *src++;
            if (upperCase)
            {
                c = CConversion::charAtari2UpperCase(c);
            }
            unsigned len = CConversion::charAtari2Host(c, dst);
            dst += len;
        }
    }
    *dst = EOS;
    return (dst >= buf_start + bufsiz - 1) ? -1 : 0;
}


/** **********************************************************************************************
 *
 * @brief Convert Atari filename to 8+3 and uppercase, if appropriate, and to host filename (utf-8)
 *
 * @param[in]   src     Atari filename
 * @param[out]  dst     buffer for host filename
 * @param[in]   bufsiz  buffer size, including end-of-string.
 *
 * @return -1 on overflow, otherwise zero
 *
 ************************************************************************************************/
int CHostXFS::atariFnameToHostFnameCond8p3
(
    uint16_t drv,
    const unsigned char *atari_fname,
    char *host_fname,
    unsigned bufsiz
)
{
    unsigned char dosname[16];
    if (!drv_longNames[drv])
    {
        nameto_8_3((const char *) atari_fname, dosname, drv_caseInsens[drv], false);
        atari_fname = dosname;
    }

    return atariFnameToHostFname(atari_fname, false, host_fname, bufsiz);
}


/// Conversion from Atari filename to 8+3 Atari filename.
/// If drive has 8+3 format, then convert name to dosname
/// and additionally to upper case, if file system is case insenstive.
/// Finally convert to host filename in utf-8 format.
#define CONV8p3(DRV, NAME, HOSTNAME) \
    char HOSTNAME[256]; \
    if (atariFnameToHostFnameCond8p3(DRV, NAME, HOSTNAME, sizeof(HOSTNAME))) \
    { \
        DebugError2("() -- cannot convert Atari filename to host format: %s ", NAME); \
        return ATARIERR_ERANGE; \
    }


/** **********************************************************************************************
 *
 * @brief [static] Get drive number from Atari drive name
 *
 * @param[in]  c    first character of an Atari path
 *
 * @return 0..NDRVS-1 if valid (upper or lower case), otherwise -1.
 *
 ************************************************************************************************/
int CHostXFS::getDrvNo(char c)
{
    char drv = CConversion::charAtari2UpperCase(c);
    if ((drv >= 'A') && (drv <= 'Z'))
        return drv - 'A';
    else
        return -1;
}


/** **********************************************************************************************
 *
 * @brief Check if a given path is an Atari path
 *
 * @param[in]   path         Atari path or not
 *
 * @return true, if path is an Atari path
 *
 ************************************************************************************************/
bool CHostXFS::isAtariPath(const char *path)
{
    if (strlen(path) >= 2)
    {
        int drv = getDrvNo(path[0]);
        if ((drv >= 0) && (path[1] == ':'))
        {
            return true;
        }
    }

    return false;
}


/** **********************************************************************************************
 *
 * @brief Convert Atari path to host path, if possible
 *
 * @param[in]   src          Atari path
 * @param[in]   default_drv  Atari drive, if src does not start with "A:" or similar
 * @param[out]  dst          buffer for host path
 * @param[in]   bufsiz       buffer size, including end-of-string.
 *
 * @return status
 * @retval 0    success
 * @retval -1   overflow
 * @retval 1    there is no host path equivalent, only characters converted
 *
 ************************************************************************************************/
int CHostXFS::atariPath2HostPath(const unsigned char *src, unsigned default_drv, char *dst, unsigned bufsiz)
{
    int retval = 0;
    const unsigned char *cp_src = src;
    int drv = getDrvNo(cp_src[0]);
    if ((drv >= 0) && (cp_src[1] == ':'))
    {
        cp_src += 2;
    }
    else
    {
        drv = default_drv;
    }
    bool upperCase = drv_caseInsens[drv];   // 8+3 drives usually also are case-insensitive

    if (cp_src[0] == '\\')
    {
        // absolute Atari path
        const char *host_root = drv_host_path[drv];
        if (host_root == nullptr)
        {
            cp_src = src;
            DebugWarning2("() - Atari path has no host path equivalent: %s", cp_src);
            upperCase = false;
            retval = 1;     // left Atari path unchanged
        }
        else
        {
            unsigned len = strlen(host_root);
            if (len >= bufsiz)
            {
                DebugError2("() - buffer overflow");
                return -1;
            }
            strcpy(dst, host_root);
            dst += len;
            bufsiz -= len;
        }
    }

    if (atariFnameToHostFname(cp_src, upperCase, dst, bufsiz))
    {
        retval = -1;    // overflow
    }

    return retval;
}


/** **********************************************************************************************
 *
 * @brief [static] Convert host filename to Atari filename, character and path separator
 *
 * @param[in]   src      host filename
 * @param[out]  dst      Atari filename
 * @param[in]   bufsiz   buffer size, including end-of-string.
 *
 * @return -1 on overflow, otherwise zero
 *
 * @note There is no uppercase conversion.
 *
 ************************************************************************************************/
int CHostXFS::hostFnameToAtariFname(const char *src, unsigned char *dst, unsigned bufsiz)
{
    unsigned char *buf_start = dst;
    while (*src && (dst < buf_start + bufsiz - 1))
    {
        if (*src == '/')
        {
            src++;
            *dst++ = '\\';
        }
        else
        {
            // utf-8 -> Atari
            unsigned len = CConversion::charHost2Atari(src, dst);
            src += len;
            dst++;
        }
    }

    *dst = EOS;
    if (*src)
    {
        DebugError2("() -- file name length overflow: %s", buf_start);
    }

    return (*src == '\0') ? 0 : -1;
}


/** **********************************************************************************************
 *
 * @brief [static] Convert host filename to Atari 8+3 filename
 *
 * @param[in]   host_fname      host filename
 * @param[out]  dosname         Atari filename
 * @param[in]   upperCase       convert to uppercase
 *
 * @return true: filename was shortened
 *
 ************************************************************************************************/
bool CHostXFS::hostFnameToAtariFname8p3(const char *host_fname, unsigned char *dosname, bool upperCase)
{
    return nameto_8_3(host_fname, dosname, upperCase, true);
}


/** **********************************************************************************************
 *
 * @brief Convert host path to Atari path, for Freadlink()
 *
 * @param[in]   src          host path
 * @param[in]   default_drv  Atari drive, if src does not start with an Atari root
 * @param[out]  dst          buffer for Atari path
 * @param[in]   bufsiz       buffer size, including end-of-string.
 *
 * @return status
 * @retval 0    success
 * @retval -1   overflow
 * @retval 1    already an Atari path, only characters converted
 *
 ************************************************************************************************/
int CHostXFS::hostPath2AtariPath(const char *src, unsigned default_drv, char unsigned *dst, unsigned bufsiz)
{
    int retval = 0;

    if (src[0] == '/')
    {
        /*
        * absolute host path -> absolute Atari path
        */
        if (bufsiz < 4)
        {
            return -1;
        }

        unsigned drv;
        for (drv = 0; drv < NDRIVES; drv++)
        {
            const char *host_root = drv_host_path[drv];
            if (host_root != nullptr)
            {
                unsigned len = strlen(host_root);
                if (!strncmp(src, host_root, len))
                {
                    *dst++ = drv + 'A';
                    *dst++ = ':';
                    *dst++ = '\\';
                    bufsiz -= 3;
                    src += len;
                    if (src[0] == '/')
                    {
                        src++;  // avoid double separator
                    }
                    break;
                }
            }
        }

        if (drv >= NDRIVES)
        {
            *dst++ = default_drv + 'A';
            *dst++ = ':';
            *dst++ = '\\';
            bufsiz -= 3;
        }
    }
    else
    {
        // The path does not describe an absolute host path
        int drv = getDrvNo(src[0]);
        if ((drv >= 0) && (src[1] == ':'))
        {
            DebugWarning2("() - Host path already is an Atari path: %s", src);
            retval = 1;
        }
    }

    if (hostFnameToAtariFname(src, dst, bufsiz))
    {
        retval = -1;
    }

    return retval;
}


/** **********************************************************************************************
 *
 * @brief [static] Check if an 8+3 filename matches an 8+3 search pattern (each 12 bytes)
 *
 * @param[in]   pattern      internal 8+3 representation of search pattern, for Fsfirst() and Fsnext()
 * @param[out]  fname        internal 8+3 representation of filename
 * @param[in]   upperCase    case insensitive compare
 *
 * @return match result
 *
 * @note Byte 11 is the search attribute, respectively the file attribute. '?' is a wildcard.
 *
 * @note Attribute comparison rules:
 *    1) ReadOnly and Archive are always ignored.
 *    2) If the search attribute is 8, exactly those files with Volume flag match,
 *       also hidden ones.
 *    3) If search attribute is different from 8, regular files always match.
 *    4) If search attribute is different from 8, directories are only found if bit 4 is set.
 *    5) If search attribute is different from 8, volume names are only found if bit 3 is set.
 *    6) If search attribute is different from 8, hiden and system files, including
 *       directories and volume names, are only match, if the respective bit in the search
 *       attribute is set.
 *
 *  @note match examples (bits ReadOnly and Archive are ignored):
 *    8    all files with bit 3 set (volumes)
 *    0    only regular files
 *    2    regular and hidden files
 *    6    regular, hidden and system files
 *  $10    regular files and regular subdirectories
 *  $12    regular and hidden files and subdirectories
 *  $16    regular and hidden and system files and directories
 *   $a    regular and hidden files and volume names
 *   $e    regular and hidden and system files and volume names
 *  $1e    everything
 *
 ************************************************************************************************/
bool CHostXFS::filename8p3_match(const char *pattern, const char *fname, bool upperCase)
{
    if (fname[0] == '\xe5')     // search for deleted file
    {
        return((pattern[0] == '?') || (pattern[0] == fname[0]));
    }

    // compare 11 characters (8 plus 3)

    for (int i = 10; i >= 0; i--)
    {
        char c1 = *pattern++;
        char c2 = *fname++;
        if (c1 != '?')
        {
            if (upperCase)
            {
                c1 = CConversion::charAtari2UpperCase(c1);
                c2 = CConversion::charAtari2UpperCase(c2);
            }
            if (c1 != c2)
            {
                return false;
            }
        }
    }

    // compare attribute

    char c1 = *pattern;
    char c2 = *fname;

//    if (c1 == F_ARCHIVE)
//        return(c1 & c2);
    c2 &= F_SUBDIR + F_SYSTEM + F_HIDDEN + F_VOLUME;
    if (!c2)
        return true;
    if ((c2 & F_SUBDIR) && !(c1 & F_SUBDIR))
        return false;
    if ((c2 & F_VOLUME) && !(c1 & F_VOLUME))
        return false;
    if (c2 & (F_HIDDEN | F_SYSTEM))
    {
        c2 &= (F_HIDDEN | F_SYSTEM);
        c1 &= (F_HIDDEN | F_SYSTEM);
    }

    return (bool) (c1 & c2);
}


/** **********************************************************************************************
 *
 * @brief [static] Convert first Atari path element to internal 8+3 format in Atari DTA
 *
 * @param[in]   path        Atari path
 * @param[out]  name        internal 8+3 representation, for Fsfirst() and Fsnext()
 * @param[in]   upperCase   convert to uppercase
 *
 * @return true: the path element was truncated
 *
 * @note On file systems with long filenames, Fsfirst()/Fsnext() should not convert to
 *       uppercase, unless the file system is case insensitive.
 *
 * The first path element (before '\' or EOS) is converted to the 8+3 format that is internally
 * stored inside the DTA.
 *
 ************************************************************************************************/
bool CHostXFS::pathElemToDTA8p3(const unsigned char *path, unsigned char *name, bool upperCase)
{
    bool truncated = false;

    // special case "." and ".."

    if (path[0] == '.')
    {
        if (path[1] == '\0')
        {
            *name++ = '.';      // "." -> ".          "
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            return false;
        }

        if ((path[1] == '.') && (path[2] == '\0'))
        {
            *name++ = '.';      // ".." -> "..         "
            *name++ = '.';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            *name++ = ' ';
            return false;
        }
    }

    // copy a maximum of eight characters for filename

    int i;
    for (i = 0; (i < 8) && (*path) &&
         (*path != '\\') && (*path != '*') && (*path != '.') && (*path != ' '); i++)
    {
        *name++ = (upperCase) ? CConversion::charAtari2UpperCase(*path++) : *path++;
    }

    // determine the fill character, that will be used to fill the complete eight characters

    if (i == 8)
    {
        while ((*path) && (*path != ' ') && (*path != '\\') && (*path != '.'))
        {
            path++;
            truncated = true;
        }
    }

    char c = (*path == '*') ? '?' : ' ';
    if (*path == '*')
        path++;
    if (*path == '.')
        path++;

    // fill up the remaining name up to eight characters

    for (;i < 8; i++)
    {
        *name++ = c;
    }

    // copy a maximum of three characters for the filename extension

    for (i = 0; (i < 3) && (*path) &&
         (*path != '\\') && (*path != '*') && (*path != '.') && (*path != ' '); i++)
    {
        *name++ = (upperCase) ? CConversion::charAtari2UpperCase(*path++) : *path++;
    }

    if ((*path) && (*path != '\\') && (*path != '*'))
        truncated = true;

    // determine the fill character

    c = (*path == '*') ? '?' : ' ';

    // fill up the remaining extension up to three characters

    for (;i < 3; i++)
    {
        *name++ = c;
    }

    return truncated;
}


// check if drive is valid and writeable
#define CHK_DRIVE_WRITEABLE(DRV) \
    CHK_DRIVE(DRV) \
    if (drv_readOnly[DRV]) \
    { \
        return EWRPRO; \
    }


// get valid 68k pointer
#define GET_PTR_68K(h32val, be32val) \
    uint32_t h32val = be32toh(be32val); \
    if (h32val >= mem68kSize) \
    { \
        DebugError2("() - invalid 68k pointer"); \
        return TOS_EINVAL; \
    }

// get valid non-zero 68k pointer
#define GET_PTR_NZ_68K(h32val, be32val) \
    uint32_t h32val = be32toh(be32val); \
    if ((h32val >= mem68kSize) || (h32val == 0)) \
    { \
        DebugError2("() - invalid non-zero 68k pointer"); \
        return TOS_EINVAL; \
    }

// get valid drive given in big-endian
#define GET_DRV_68K(be16val) \
    uint16_t drv = be16toh(be16val); \
    if ((drv >= NDRIVES) || (drv_host_path[drv] == nullptr)) \
    { \
        return EDRIVE; \
    }

// get valid drive given in big-endian and check for change
#define GET_DRV_68K_CHG(DRV, be16val) \
    uint16_t DRV = be16toh(be16val); \
    if ((DRV >= NDRIVES) || (drv_host_path[DRV] == nullptr)) \
    { \
        return EDRIVE; \
    } \
    if (drv_changed[DRV]) \
    { \
        return E_CHNG; \
    }

// get valid drive given in big-endian and check for change
#define GET_DRV_68K_CHG_WRITABLE(DRV, be16val) \
    GET_DRV_68K_CHG(DRV, be16val) \
    if (drv_readOnly[DRV]) \
    { \
        return EWRPRO; \
    }

// check if drive is valid
#define CHK_DRIVE(DRV) \
    if ((DRV >= NDRIVES) || (drv_host_path[DRV] == nullptr)) \
    { \
        return EDRIVE; \
    } \
    if (drv_changed[DRV]) \
    { \
        return E_CHNG; \
    } \


/** **********************************************************************************************
 *
 * @brief Atari callback: Synchronise a drive, i.e. write back caches
 *
 * @param[in] DMD       Atari Drive Media Descriptor
 *
 * @return 0 = OK   < 0 = error  > 0 in progress
 *
 * @note This call has currently no functionality for the host file system.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_sync_NG(XFS_DMD *dmd)
{
    GET_DRV_68K(dmd->d_drive)
    DebugInfo2("(drv = %u)", drv);
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Atari callback: Synchronise a drive, i.e. write back caches
 *
 * @param[in] drv        Atari drive number 0..25
 *
 * @return 0 = OK   < 0 = error  > 0 in progress
 *
 * @note This call has currently no functionality for the host file system.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_sync(uint16_t drv)
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE(drv)
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Atari callback: Tells the host that an Atari process has terminated
 *
 * @param[in] pd                Atari process descriptor
 * @param[in] addrOffset68k     needed to dereference pointers
 *
 * @note used for tidy-up, e.g. close hanging Fsnext handles.
 *
 ************************************************************************************************/
void CHostXFS::xfs_pterm(uint32_t pd, uint8_t *addrOffset68k)
{
    DebugInfo2("() -- pd 0x%08x", pd);
    (void) addrOffset68k;

    // PD = addrOffset68k + be32toh(pptermparm->pd)), addrOffset68k;
    uint32_t act_pd = getActPd();
    DebugInfo2("() -- PD 0x%08x terminated, act_pd = 0x%08x", pd, act_pd);
    (void) act_pd;
    HostHandles::ptermOpendir(pd);
}


/** **********************************************************************************************
 *
 * @brief Atari callback: Tells the host that a Directory Descriptor will be deallocated
 *
 * @param[in] dd                MagiC directory descriptor
 * @param[in] addrOffset68k     needed to dereference pointers in dd
 *
 * @note New for MagicOnLinux
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_freeDD(HOSTXFS_DD *dd, uint8_t *addrOffset68k)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K(dmd->d_drive);
    DebugInfo2("() : drive = %u", drv);
    DebugInfo2("() : dirID = %u", dd->dirID);
    DebugInfo2("() : vRefNum = %u", dd->vRefNum);
    HostHandle_t hhdl = dd->dirID;  // host endian
    HostFD *hostFD = HostHandles::getHostFD(hhdl);
    if (hostFD == nullptr)
    {
        DebugWarning2("() -- invalid hostFD");
    }
    else
    {
        HostHandles::freeHostFD(hostFD);
    }
    (void) dd;
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Helper function to open a host path, relative or absolute
 *
 * @param[in]  drv              Atari drive number 0..25
 * @param[in]  reldir           relative directory or nullptr
 * @param[in]  rel_hhdl         hhdl for relative directory
 * @param[in]  path             host path
 * @param[in]  flags            O_PATH for root, otherwise O_DIRECTORY | O_RDONLY
 * @param[out] hhdl             handle to be passed to Atari
 * @param[out] pdir_drv         HostXFS drive, may be different from drv in case of cross-drive symlinks
 * @param[out] symlink_target   link destination string, with preceding length, see below
 * @param[out] remain_len       number of characters (not bytes!) cut off to find the symbolic link
 *
 * @note The length of the symbolic link includes the trailing NUL and must be rounded up to
 *       an even number. The length must be stored first, as 16-bit big-endian, followed by
 *       the target string, including NUL.
 *
 * @return Atari error code
 *
 * Called by xfs_drv_open() and xfs_path2DD().
 *
 ************************************************************************************************/
INT32 CHostXFS::hostpath2HostFD
(
    uint16_t drv,
    HostFD *reldir,
    uint16_t rel_hhdl,
    const char *path,
    int flags,
    HostHandle_t *hhdl,
    uint16_t *pdir_drv,
    char *symlink_target,
    unsigned *remain_len
)
{
    uint16_t dest_drv = drv;
    if (remain_len != nullptr)
    {
        *remain_len = 0;
    }
    HostFD *hostFD = HostHandles::getFreeHostFD();   // note that this is not allocated, yet
    if (hostFD == nullptr)
    {
        DebugError2("() : No host FDs left");
        *hhdl = HOST_HANDLE_INVALID;
        return ENHNDL;
    }

    int rel_fd = (reldir != nullptr) ? reldir->fd : -1;
    DebugInfo2("() : rel host fd = %d, path = \"%s\"", rel_fd, path);
    if ((rel_fd >= 0) && (path[0] == '\0'))
    {
        // the relative directory itself is addressed with an empty path
        reldir->ref_cnt++;  // TODO: correct?
        *hhdl = rel_hhdl;
        dest_drv = reldir->drv;
        DebugInfo2("() : host fd = %d (reused)", rel_fd);
    }
    else
    {
        *hhdl = HOST_HANDLE_INVALID;

        struct stat statbuf;
        int res = fstatat(rel_fd, path, &statbuf, AT_EMPTY_PATH);
        if (res < 0)
        {
            DebugWarning2("() : fstatat(\"%s\") -> %s", path, strerror(errno));

            // if handleElink is nullptr, symbolic links are not handled here.
            if ((errno == ENOENT) && (symlink_target))
            {
                // "file not found" while following symlinks, if any.
                // check for cross-XFS symlink

                // The path might be "A.LNK/BLI/BLA", where A.LNK is a symbolic link.
                // Also, the path might be "BIN/A.LNK/BLI", where "BIN" is a directory,
                // and "A.LNK" points to "A:\"", and "BLI" is a directory on "A:\BLI".
                // Procedere: reduce remaining path by removing the last element, until
                // fstatat() succeeds. Check if the found file is a symbolic link.
                // if yes, tell caller the number of removed path items, so that it
                // can advance the consumed path characters:
                // Open "C:\BIN\A.LNK\BLI" should return the descriptor for "C:\"
                // (which is ignored, because relative links are resolved inside
                // the HostXFS), the remaining path "\BLI" and the symbolic link
                // target "A:\".

                if (handleElink(rel_fd, drv, path, symlink_target, remain_len))
                {
                    DebugWarning2("() -> ELINK, remain_len = %d", *remain_len);
                    return ELINK;
                }
            }

            return CConversion::host2AtariError(errno);
        }
        DebugInfo2("() : dev=%d, ino=%d)", statbuf.st_dev, statbuf.st_ino);
        uint16_t nhhdl;
        HostFD *hostFD_exist = HostHandles::findHostFD(statbuf.st_dev, statbuf.st_ino, &nhhdl);
        if (hostFD_exist != nullptr)
        {
            DebugInfo2("() : already opened host fd = %d", hostFD_exist->fd);
            *hhdl = nhhdl;
            dest_drv = hostFD_exist->drv;
            if (pdir_drv != nullptr)
            {
                *pdir_drv = dest_drv;
            }
            return E_OK;
        }

        int dir_fd = openat(rel_fd, path, flags);
        if (dir_fd < 0)
        {
            DebugWarning2("() : openat(\"%s\") -> %s", path, strerror(errno));
            *hhdl = HOST_HANDLE_INVALID;
            return CConversion::host2AtariError(errno);
        }

        //
        // Check if hostFD->fd is valid, i.e. is inside this Atari drive
        //

        char pathbuf[1024];
        INT32 aret = hostFd2Path(dir_fd, pathbuf, sizeof(pathbuf));
        if (aret != E_OK)
        {
            // error
            close(dir_fd);
            return aret;
        }

        const char *host_root = drv_host_path[drv];
        // Note that this check fails, if the host_root has an unnecessary trailing '/'.
        unsigned len = strlen(host_root);
        if (strncmp(pathbuf, host_root, len))
        {
            DebugWarning2("() -- Host path is outside of HostXFS drive %c: \"%s\"", 'A' + drv, pathbuf);
            unsigned char atariPath[256];
            int ret = hostPath2AtariPath(pathbuf, drv, atariPath, sizeof(atariPath));
            if (ret == 0)
            {
                // The path apparently is on a different hostXFS drive.
                int dir_drv = getDrvNo(atariPath[0]);
                if ((dir_drv >= 0) && (atariPath[1] == ':') && (drv_host_path[dir_drv] != nullptr))
                {
                    DebugWarning2("() -- Atari path is \"%s\", on HostXFS drive %c:", atariPath, dir_drv + 'A');
                    dest_drv = dir_drv;
                    if (pdir_drv == nullptr)
                    {
                        // should not happen
                        DebugError2("() -- No cross-drive links possible");
                        close(dir_fd);
                        return EINTRN;
                    }
                }
                else
                {
                    // we should not get here
                    DebugError2("() -- Atari path is \"%s\", not a HostXFS drive", atariPath);
                    close(dir_fd);
                    return EINTRN;
                }
            }
            else
            if (ret == 1)
            {
                // The path apparently is an Atari path, on U: or some volume image.
                DebugWarning("() -- Atari path is \"%s\", apparently not HostXFS", atariPath);
                /*
                Wir müssen den Atari-Pfad als Symlink zurückgeben, und zwar als absoluten Symlink,
                mit Laufwerk-Angabe. path2DD muß trotzdem einen DD zurückgeben, in dem der symlink
                liegt, weil in magidos.s bei pthdd_link der DD per unlock_dd freigeben wird, ohne
                auf NULL zu testen. Vielleicht sollten wir das noch einbauen.
                */
                close(dir_fd);
                return EPTHNF;
            }
        }

        //
        // new path is valid, continue
        //

        hostFD->fd = dir_fd;
        hostFD->drv = dest_drv;
        int ret = fstat(hostFD->fd, &statbuf);
        if (ret < 0)
        {
            close(hostFD->fd);
            DebugWarning2("() : fstat(\"%s\") -> %s", path, strerror(errno));
            *hhdl = HOST_HANDLE_INVALID;
            return CConversion::host2AtariError(errno);
        }

        //DebugInfo2("() : dev=%d, ino=%d)", statbuf.st_dev, statbuf.st_ino);
        hostFD->dev = statbuf.st_dev;
        hostFD->ino = statbuf.st_ino;

        *hhdl = HostHandles::allocHostFD(&hostFD, OM_NOCHECK);
        if (*hhdl == 0xffff)
        {
            DebugError2("() -> EACCDN");
            return EACCDN;
        }
        DebugInfo2("() : host fd = %d", hostFD->fd);
    }

    if (pdir_drv != nullptr)
    {
        *pdir_drv = dest_drv;
    }

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Helper for Freadlink() and ELINK handling
 *
 * @param[in]  dir_fd           host directory handle
 * @param[in]  drv              Atari drive
 * @param[in]  host_name        name of a symbolic link
 * @param[out] buf              read buffer
 * @param[in]  bufsiz           size of read buffer
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::readAtariSymlink
(
    int dir_fd,
    uint16_t drv,
    const char *host_name,
    unsigned char *buf,
    uint16_t bufsiz
)
{
    char host_target[1024];
    int nbytes = readlinkat(dir_fd, host_name, host_target, sizeof(host_target) - 1);
    if (nbytes < 0)
    {
        DebugError2("() : readlinkat(\"%s\") -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }
    host_target[nbytes] = '\0';
    if (nbytes == sizeof(host_target) - 1)
    {
        DebugWarning2("() : The symlink target probably was truncated: \"%s\"", host_target);
    }

    // convert host path to Atari path
    DebugWarning2("() -- host target: %s", host_target);
    if (hostPath2AtariPath(host_target, drv, (unsigned char *) buf, bufsiz) < 0)
    {
        DebugError2("() : cannot convert host path \"%s\" to Atari path", host_target);
        if (bufsiz < strlen(host_target) + 1)
        {
            return ATARIERR_ERANGE;  // buffer too small
        }
        strcpy((char *) buf, host_target);   // just copy host path
    }
    DebugWarning2("() -- Atari target: %s", buf);

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Helper ELINK handling, return symbolic link to MagiC kernel for further processing
 *
 * @param[in]  dir_fd       host directory file descriptor
 * @param[in]  drv          Atari drive
 * @param[in]  pxattr       filename, already converted from Atari to host
 * @param[out] atari_target Store symbolic link here. Attention: see note below!
 * @param[out] remain_len   number of characters (not bytes!) cut off to find the symbolic link
 *
 * @return true, if symlink is returned
 *
 * @note The length of the symbolic link includes the trailing NUL and must be rounded up to
 *       an even number. The length must be stored first, as 16-bit big-endian, followed by
 *       the target string, including NUL.
 *
 ************************************************************************************************/
bool CHostXFS::handleElink
(
    int dir_fd,
    uint16_t drv,
    const char *host_name,
    char *atari_target,
    unsigned *p_remain_len
)
{
    DebugWarning2("() : Check for symlink: \"%s\"", host_name);

    //
    // loop over all path elements, until we find the symbolic link
    //

    struct stat statbuf;
    char buf[1024];
    const char *curr_elem = host_name;
    do
    {
        const char *end_elem = strchr(curr_elem, '/');

        if (end_elem == nullptr)
        {
            strcpy(buf, host_name);
        }
        else
        {
            unsigned len = end_elem - host_name;
            memcpy(buf, host_name, len);
            buf[len] = '\0';
            end_elem++;
        }

        // Is the partial part valid?
        DebugWarning2("() : check path \"%s\" for symlink", buf);
        int ret = fstatat(dir_fd, buf, &statbuf, AT_EMPTY_PATH | AT_SYMLINK_NOFOLLOW);
        if (ret)
        {
            DebugWarning2("() : invalid path \"%s\"", buf);
            break;
        }

        if ((statbuf.st_mode & S_IFMT) == S_IFLNK)
        {
            // Symbolic link found. Read and convert to Atari format.

            char target_buf[1024];
            if (!readAtariSymlink(dir_fd, drv, buf, (unsigned char *) target_buf, sizeof(target_buf)))
            {
                if (isAtariPath(target_buf))
                {
                    DebugWarning2("() : Atari symlink target = \"%s\"", target_buf);
                    unsigned len = (strlen(target_buf) + 2) & ~1;  // including NUL, round up to even number
                    char *dst = atari_target;
                    if ((dst != nullptr) && (len <= 256))
                    {
                        // return symbolic link target as string to MagiC kernel
                        // Note that this a kind of Pascal string, whose first two
                        // bytes contain the string length

                        *dst++ = len >> 8;      // upper byte of length
                        *dst++ = (char) len;    // lower byte of length
                        memcpy(dst, target_buf, len);

                        unsigned remain_len = 0;
                        if ((end_elem != nullptr) && end_elem[0])
                        {
                            remain_len = CConversion::hostStringLength(end_elem, false);

                            //
                            // kind of hack: add one if no trailing '/',
                            // because the trailing slash already had been removed by the
                            // caller (?)
                            //

                            int hlen = strlen(end_elem);
                            bool trailing_slash = (hlen > 0) && (end_elem[hlen - 1] == '/');
                            if ((remain_len > 0) && !trailing_slash)
                            {
                                remain_len++;
                            }
                        }

                        if (p_remain_len != nullptr)
                        {
                            *p_remain_len = remain_len;
                        }
                        else
                        if (remain_len != 0)
                        {
                            DebugError2("() : remain_len = %d, should be zero", remain_len);
                        }

                        return true;
                    }
                    else
                    {
                        DebugError2("() : cannot return symbolic link");
                        return false;
                    }
                }
                else
                {
                    DebugWarning2("() : host symlink target = \"%s\"", target_buf);
                }
            }
        }

        curr_elem = end_elem;
    }
    while (curr_elem != nullptr);

    return false;
}


/** **********************************************************************************************
 *
 * @brief Open a drive, i.e. fill in a descriptor (newer variant, experimental)
 *
 * @param[in,out]  dmd              drive media descriptor
 * @param[in]      addrOffset68k    Host address of 68k memory
 *
 * @return 0 for OK or negative error code
 *
 * @note Due to a bug in Calamus (Atari program), drive M: must never return an error code.
 *
 * @note If this function returns error EDRIVE, the MagiC kernel will try to open the drive
 *       with the internal FAT file system driver.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_drv_open_NG(XFS_DMD *dmd, uint8_t *addrOffset68k)
{
    GET_DRV_68K(dmd->d_drive)
    GET_PTR_NZ_68K(root68k, dmd->d_root)
    HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + root68k);

    DebugInfo2("(drv = %u (%c:), xfs = 0x%08x)", drv, 'A' + drv, be32toh(dmd->d_xfs));

    if (dmd->d_xfs != 0)
    {
        // DMD already initialised, just ask for disk change
        DebugInfo2("() -> %d", (drv_changed[drv]) ? E_CHNG : E_OK);
        return (drv_changed[drv]) ? E_CHNG : E_OK;
    }

    drv_changed[drv] = false;        // reset disk change
    const char *pathname = drv_host_path[drv];

    // Obtain handle for root directory
    // Note that the combination
    //  name_to_handle_at() .. open_by_handle_at()
    // does not work at all for user applications and just leads to
    // "operation not permitted".
    // The call
    //  name_to_handle_at(-1, path, &fd->fh,  &fd->mount_id, AT_HANDLE_FID)
    // could only be used to retrieve a unique file handle to later
    // identify the file, otherwise the "fh" will be useless.

    DebugInfo2("() : open directory \"%s\"", pathname);

    HostHandle_t hhdl;
    INT32 atari_ret = hostpath2HostFD(drv, nullptr, -1, pathname, /* O_PATH*/ O_DIRECTORY | O_RDONLY,
                                 &hhdl, nullptr, nullptr, nullptr);

    dd->dirID = hhdl;           // host endian format
    dd->vRefNum = drv;          // host endian
    DebugInfo2("() -> %d", atari_ret);

    return atari_ret;
}


/** **********************************************************************************************
 *
 * @brief Open a drive, i.e. fill in a descriptor for it, if valid
 *
 * @param[in]  drv                   Atari drive number 0..25 for A: .. Z:
 * @param[out] dd                    directory descriptor of the drive's root directory
 * @param[in]  flg_ask_diskchange    only ask if disk has been changed
 *
 * @return 0 for OK or negative error code
 *
 * @note Due to a bug in Calamus (Atari program), drive M: must never return an error code.
 * @note Due to a design flaw, dd points to a 6-byte memory block located on the 68k stack.
 *       MACXFS.S copies these six bytes later to a newly allocated DD block that would have space for
 *       94 bytes, ie. another 88 bytes.
 *
 * @note If this function returns error EDRIVE, the MagiC kernel will try to open the drive
 *       with the internal FAT file system driver.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_drv_open(uint16_t drv, MXFSDD *dd, int32_t flg_ask_diskchange)
{
    DebugInfo2("(drv = %u (%c:), flg = 0x%08x)", drv, 'A' + drv, flg_ask_diskchange);

    if (flg_ask_diskchange)
    {
        DebugInfo2("() -> %d", (drv_changed[drv]) ? E_CHNG : E_OK);
        return (drv_changed[drv]) ? E_CHNG : E_OK;
    }

    drv_changed[drv] = false;        // reset disk change

    const char *pathname = drv_host_path[drv];
    if (pathname == nullptr)
    {
        DebugInfo2("() -> EDRIVE");
        return EDRIVE;
    }

    // Obtain handle for root directory
    // Note that the combination
    //  name_to_handle_at() .. open_by_handle_at()
    // does not work at all for user applications and just leads to
    // "operation not permitted".
    // The call
    //  name_to_handle_at(-1, path, &fd->fh,  &fd->mount_id, AT_HANDLE_FID)
    // could only be used to retrieve a unique file handle to later
    // identify the file, otherwise the "fh" will be useless.

    DebugInfo2("() : open directory \"%s\"", pathname);

    HostHandle_t hhdl;
    INT32 atari_ret = hostpath2HostFD(drv, nullptr, -1, pathname, /* O_PATH*/ O_DIRECTORY | O_RDONLY,
                                     &hhdl, nullptr, nullptr, nullptr);

    dd->dirID = hhdl;           // host endian format
    dd->vRefNum = drv;          // host endian
    DebugInfo2("() -> dirID %u", hhdl);

    return atari_ret;
}


/** **********************************************************************************************
 *
 * @brief Make an Atari drive invalid ("close")
 *
 * @param[in]  dmd      drive media descriptor
 * @param[in]  mode     0: close if possible, otherwise return error
 *                      1: forced close, always return E_OK
 *
 * @return 0 for OK or negative error code
 *
 * @note TODO: free all handles referring to that "drive"
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_drv_close_NG(XFS_DMD *dmd, uint16_t mode)
{
    GET_DRV_68K(dmd->d_drive)
    DebugInfo2("(drv = %u, mode = %u)", drv, mode);

    if ((mode == 0) && (drv == 'C' - 'A'))
    {
        DebugError2("() - rejected attempt to close C:");
        return EACCDN;
    }

    drv_host_path[drv] = nullptr;
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Make an Atari drive invalid ("close")
 *
 * @param[in]  drv      Atari drive number 0..25
 * @param[in]  mode     0: close if possible, otherwise return error
 *                      1: forced close, always return E_OK
 *
 * @return 0 for OK or negative error code
 *
 * @note TODO: free all handles referring to that "drive"
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_drv_close(uint16_t drv, uint16_t mode)
{
    DebugInfo2("(drv = %u, mode = %u)", drv, mode);
    CHK_DRIVE(drv)

    if ((mode == 0) && (drv == 'C' - 'A'))
    {
        DebugError2("() - rejected attempt to close C:");
        return EACCDN;
    }

    drv_host_path[drv] = nullptr;
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Open Atari path or partial path, up to symbolic link or filename
 *
 * @param[out]     dd               if success, this structure describes the opened directory
 *                                  or, if ELINK is returned, that of the symbolic link
 * @param[in]      rel_dd           parent directory, search from here
 * @param[in,out]  ppathname        Atari path, in: search this, out: remaining path
 * @param[in]      mode             0: pathname is a file, 1: pathname is a directory
 * @param[in,out]  dir_drive        destination drive, only set for intra-HostXFS-cross-drive links!
 * @param[out]     symlink_target   link destination string
 * @param[in]      addrOffset68k    Host address of 68k memory
 *
 * @note <symlink> is only evaluated in case the function returns ELINK.
 *       <*pathname> then shall point to the remaining path after the symbolic link.
 * @note Return NULL for symlink if the parent of the root directory was selected. This allows
 *       the MagiC kernel to go from U:\A back to U:\.
 *       TODO: test and implement, if missing
 * @note The remaining path must be returned without leading path separator "\"
 * @note <dir_drive> might be different from rel_dd->dd_dmd->d_drive in case the drive is changed during
 *       path evaluation.
 *
 * @return 0 for OK, ELINK for symbolic link or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_path2DD_NG
(
    HOSTXFS_DD *dd, const HOSTXFS_DD *rel_dd, const char **ppathname,
    uint16_t mode, uint16_t *dir_drive, char **symlink_target,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, rel_dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive)
    const char *pathname = *ppathname;
    DebugInfo2("(drv = %u (%c:), mode = %d, dirID = %d, vRefNum = %d, name = \"%s\")",
         drv, 'A' + drv, mode, rel_dd->dirID, rel_dd->vRefNum, pathname);

    // host path may contain multi-byte characters!
    char host_pathbuf[1024];
    char *host_p;
    // Atari path has single-byte characters only
    const char *atari_p;

    bool upperCase = drv_caseInsens[drv];   // 8+3 drives usually also are case-insensitive
    atariFnameToHostFname((const uint8_t *) pathname, upperCase, host_pathbuf, sizeof(host_pathbuf));
    DebugInfo2("() - host path is \"%s\"", host_pathbuf);
    if (mode == 0)
    {
        //
        // The path refers to a file. Remove filename from path.
        //

        host_p = strrchr(host_pathbuf, '/');
        if (host_p != nullptr)
        {
            *host_p++ = 0;
            atari_p = strrchr(pathname, '\\');
            atari_p++;
        }
        else
        {
            host_p = host_pathbuf;    // the file is directly located inside the given directory
            *host_p = '\0';
            atari_p = pathname;
        }
        DebugInfo2("() - remaining host path with filename removed is \"%s\"", host_pathbuf);
    }
    else
    {
        //
        // The path refers to a directory
        //

        host_p = host_pathbuf + strlen(host_pathbuf);
        atari_p = pathname + strlen(pathname);
    }

    HostHandle_t hhdl_rel = rel_dd->dirID;  // host endian
    HostFD *rel_hostFD = HostHandles::getHostFD(hhdl_rel);
    if (rel_hostFD == nullptr)
    {
        DebugWarning2("() -> EINTRN");
        return EINTRN;
    }

    // O_PATH or O_DIRECTORY | O_RDONLY?
    HostHandle_t hhdl;
    uint16_t dest_drv;      // cross-drive link?
    unsigned remain_len;    // remaining characters (not bytes!) after found symbolic link
    INT32 atari_ret = hostpath2HostFD(drv, rel_hostFD, hhdl_rel, host_pathbuf, /*O_PATH?*/ O_DIRECTORY | O_RDONLY,
                                     &hhdl, &dest_drv, *symlink_target, &remain_len);

    #if 1
    if (atari_ret == ELINK)
    {
        DebugWarning2("() - ELINK: pathname = %s", pathname);
        DebugWarning2("() - ELINK: atari_p = %s", atari_p);
        DebugWarning2("() - ELINK: remain_len = %u", remain_len);
    }
    #endif

    dd->dirID = hhdl;
    dd->vRefNum = rel_dd->vRefNum;

    int len = atari_p - pathname;   // length of consumed atari path
    if (len >= (int) remain_len)
    {
        len -= remain_len;          // leave part after detected symbolic link
    }
    else
    {
        len = 0;
        DebugError2("() : ASSERT len = %d, remain_len = %d", len, remain_len);
    }
    *ppathname = pathname + len;    // remaining path
    if (drv != dest_drv)
    {
        *dir_drive = dest_drv;      // intra-XFS symlink points to different drive
    }

    #if 1
    if (atari_ret == ELINK)
    {
        DebugWarning2("() - ELINK: *ppathname = \"%s\"", *ppathname);
        DebugWarning2("() - ELINK: *dir_drive = %u", *dir_drive);
    }
    #endif

    /*
    DebugWarning("Atari interrupts disabled for debugging. Remove this later!");
    extern bool CMagiC__sNoAtariInterrupts;
    CMagiC__sNoAtariInterrupts = true;      // TODO: remove!!
    extern volatile unsigned char sExitImmediately;
    sExitImmediately = 0;
    */

    DebugInfo2("() -> dirID %u, ret = %d, dest_drv = %c", hhdl, atari_ret, 'A' + dest_drv);
    return atari_ret;
}




/** **********************************************************************************************
 *
 * @brief Open Atari path or partial path, up to symbolic link or filename
 *
 * @param[in]  mode         0: pathname is a file, 1: pathname is a directory
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  rel_dd       parent directory, search from here
 * @param[in]  pathname     Atari path
 * @param[out] remain_path  remaining path after evaluation, i.e. filename if mode=1, or after symlink
 * @param[out] symlink_dd   directory of the first symbolic link in the path
 * @param[out] symlink_target   link destination as Pascal string, on even address, 16-bit for length
 * @param[out] dd           if success, this structure describes the opened directory
 * @param[out] dir_drive    normally drv (Attention: convert to big-endian!)
 *
 * @note <symlink> and <symlink_dd> are only evaluated in case the function returns ELINK.
 *       <remain_path> then shall point to the remaining path after the symbolic link.
 * @note The symbolic link handling was designed for classic MacOS. The link contains a string
 *       describing the link destination. This string returned in <symlink> must be located on an
 *       even address, zero-terminated and is preceded with 16-bit length (including trailing zero).
 *       The length is stored in  big-endian mode. The storage <symlink> points to
 *       will be immmediately copied by the MagiC kernel.
 * @note Return NULL for symlink if the parent of the root directory was selected. This allows
 *       the MagiC kernel to go from U:\A back to U:\.
 *       TODO: test and implement, if missing
 * @note <remain_path> is returned without leading path separator "\"
 * @note <dir_drive> might be different from drv in case the drive is changed during
 *       path evaluation.
 *
 * @return 0 for OK, ELINK for symbolic link or negative error code
 *
 * @note Due to a design flaw, dd points to a 6-byte memory block located on the 68k stack.
 *       MACXFS.S copies these six bytes later to a newly allocated DD block that would have space for
 *       94 bytes, ie. another 88 bytes.
 * @note Unfortunately, the XFS function mxfs_freeDD() in MACXFS.S just frees the internal
 *       memory block (IMB) instead of calling the host before. This is a severe design
 *       flaw in MAC_XFS and has historical reasons, because classic MacOS could address
 *       each file or folder in the system with a combination of a 16-bit volume reference
 *       number and a 32-bit file number, kind of inode.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_path2DD
(
    uint16_t mode,
    uint16_t drv, const MXFSDD *rel_dd, const char *pathname,
    const char **remain_path, MXFSDD *symlink_dd, const char **symlink_target,
    MXFSDD *dd,
    UINT16 *dir_drive
)
{
    DebugInfo2("(drv = %u (%c:), mode = %d, dirID = %d, vRefNum = %d, name = \"%s\")",
         drv, 'A' + drv, mode, rel_dd->dirID, rel_dd->vRefNum, pathname);
    CHK_DRIVE(drv)

    // host path may contain multi-byte characters!
    char host_pathbuf[1024];
    char *host_p;
    // Atari path has single-byte characters only
    const char *atari_p;

    bool upperCase = drv_caseInsens[drv];   // 8+3 drives usually also are case-insensitive
    atariFnameToHostFname((const uint8_t *) pathname, upperCase, host_pathbuf, sizeof(host_pathbuf));
    DebugInfo2("() - host path is \"%s\"", host_pathbuf);
    if (mode == 0)
    {
        // The path refers to a file. Remove filename from path.
        host_p = strrchr(host_pathbuf, '/');
        if (host_p != nullptr)
        {
            *host_p++ = 0;
            atari_p = strrchr(pathname, '\\');
            atari_p++;
        }
        else
        {
            host_p = host_pathbuf;    // the file is directly located inside the given directory
            *host_p = '\0';
            atari_p = pathname;
        }
        DebugInfo2("() - remaining host path with filename removed is \"%s\"", host_pathbuf);
    }
    else
    {
        host_p = host_pathbuf + strlen(host_pathbuf);
        atari_p = pathname + strlen(pathname);
    }

    HostHandle_t hhdl_rel = rel_dd->dirID;  // host endian
    HostFD *rel_hostFD = HostHandles::getHostFD(hhdl_rel);
    if (rel_hostFD == nullptr)
    {
        DebugWarning2("() -> EINTRN");
        return EINTRN;
    }

    // O_PATH or O_DIRECTORY | O_RDONLY?
    HostHandle_t hhdl;
    uint16_t dest_drv;      // cross-drive link?
    INT32 atari_ret = hostpath2HostFD(drv, rel_hostFD, hhdl_rel, host_pathbuf, /*O_PATH?*/ O_DIRECTORY | O_RDONLY,
                                     &hhdl, &dest_drv, nullptr, nullptr);

    /*
    // Note that O_DIRECTORY is essential, otherwise fdopendir() will refuse
    int dir_fd = openat(rel_fd, pathbuf, O_DIRECTORY | O_RDONLY);
    if (dir_fd < 0)
    {
        DebugWarning2("() : openat() -> %s", strerror(errno));
        return CConversion::Host2AtariError(errno);
    }
    HostHandle_t hhdl = HostHandles::alloc(sizeof(dir_fd));
    if (hhdl == HOST_HANDLE_INVALID)
    {
        DebugError("No host handles left");
        return ENHNDL;
    }
    HostHandles::putInt(hhdl, dir_fd);
    */

    dd->dirID = hhdl;
    dd->vRefNum = rel_dd->vRefNum;

    int len = atari_p - pathname;  // length of consumed atari path
    *remain_path = pathname + len;
    *dir_drive = htobe16(dest_drv);  // big endian

    // dummy, no symlink handling
    *symlink_target = pathname + strlen(pathname);
    symlink_dd->dirID = -1;
    symlink_dd->vRefNum = dd->vRefNum;

    /*
    DebugWarning("Atari interrupts disabled for debugging. Remove this later!");
    extern bool CMagiC__sNoAtariInterrupts;
    CMagiC__sNoAtariInterrupts = true;      // TODO: remove!!
    extern volatile unsigned char sExitImmediately;
    sExitImmediately = 0;
    */

    // TODO: How and when will thís handle ever be closed?
    //       Maybe we should reuse the same handle for the
    //       same directory?

    DebugInfo2("() -> dirID %u, ret = %d, dest_drv = %c", hhdl, atari_ret, 'A' + dest_drv);
    return atari_ret;
}


/** **********************************************************************************************
 *
 * @brief Check if a host directory entry matches Fsfirst/next search pattern
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dir_fd       directory
 * @param[in]  entry        directory entry
 * @param[out] dta          file found and internal data for Fsnext
 *
 * @return 0: found, 1: mismatch, 2: symbolic link, <0: error
 *
 * @note The drive number is needed to determine, if the file system is case-insensitive
 *
 ************************************************************************************************/
int CHostXFS::_snext(uint16_t drv, int dir_fd, const struct dirent *entry, MX_DTA *dta, char *symlink_target)
{
    unsigned char atariname[256];   // long filename in Atari charset
    unsigned char dosname[14];      // internal, 8+3

    DebugInfo2("() - %d \"%s\"", entry->d_type, entry->d_name);
    // Convert character set and path separator ('\' -> '/')
    hostFnameToAtariFname(entry->d_name, atariname, sizeof(atariname));
    bool convUpper = drv_caseInsens[drv];
    if (pathElemToDTA8p3(atariname, dosname, convUpper))  // .. and to 8+3
    {
        return -1;   // filename too long
    }

    /*
    * The matching function needs both, filename and type (directory or regular file),
    * of the directory enty.
    * The entry can be a symbolic link, which must be followed first.
    * This is done by openat()
    */

    int fd = openat(dir_fd, entry->d_name, O_RDONLY);
    if (fd < 0)
    {
        DebugWarning2("() : openat(\"%s\") -> %s", entry->d_name, strerror(errno));

        if (errno == ENOENT)
        {
            // "file not found" while following symlinks, if any.
            // check for cross-XFS symlink

            if (handleElink(dir_fd, drv, entry->d_name, symlink_target, nullptr))
            {
                // It is essential to fill out the name here, because the caller shall get the
                // name of the link, not the name of the link target.
                hostFnameToAtariFname8p3(entry->d_name, (unsigned char *) dta->dta_name, convUpper);

                return 2;
            }
        }

        return -3;
    }

    struct stat statbuf;
    int ret = fstat(fd, &statbuf);
    close(fd);
    if (ret < 0)
    {
        DebugWarning2("() : fstat(\"%s\") -> %s", entry->d_name, strerror(errno));
        return -4;
    }

    /*
    * Now as we have the statbuf, we can ignore entry->d_type, which can be a symbolic link,
    * and derive the Atari attrib from statbuf.
    * Then finally run the matching test.
    */
    dosname[11] = statbuf2attrib(&statbuf, nullptr);
    if (!filename8p3_match(dta->sname, (char *) dosname, convUpper))
    {
        return 1;   // mismatch in name pattern or attribute
    }

    //
    // fill DTA
    //

    if (dosname[11] == F_SUBDIR)
    {
        dta->dta_len = 0;
    }
    else
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wtype-limits"      // suppress compiler warning for 32-bit target
    if (statbuf.st_size >= 0x100000000)
    {
        DebugWarning2("() -- file size > 4 GB, shown as zero length");
        dta->dta_len = 0;
    }
    else
#pragma GCC diagnostic pop
    {
        dta->dta_len = htobe32((uint32_t) statbuf.st_size);
    }

    dta->dta_attribute = (char) dosname[11];
    if (!(statbuf.st_mode & __S_IWRITE))
    {
        dta->dta_attribute |= F_RDONLY;
    }

    hostFnameToAtariFname8p3(entry->d_name, (unsigned char *) dta->dta_name, convUpper);
    const struct timespec *mtime = &statbuf.st_mtim;
    uint16_t time, date;
    CConversion::hostDateToDosDate(mtime->tv_sec, &time, &date);
    dta->dta_time = htobe16(time);
    dta->dta_date = htobe16(date);

    return 0;
}


// perform various checks to the directory file descriptor
#define GET_hhdl_hostFD_dir_fd(DD, HHDL, HOST_FD, DIR_FD) \
    HostHandle_t HHDL = DD->dirID; \
    HostFD *HOST_FD = HostHandles::getHostFD(HHDL); \
    if (HOST_FD == nullptr) \
    { \
        return EINTRN; \
    } \
    int DIR_FD = HOST_FD->fd; \
    if (DIR_FD == -1) \
    { \
        return EINTRN; \
    }


/** **********************************************************************************************
 *
 * @brief Scan a directory and remember search position for following Fsnext
 *
 * @param[in]  dd               directory, search here
 * @param[in]  name             search pattern in 8+3 name scheme
 * @param[out] dta              file found and internal data for Fsnext
 * @param[out] attrib           search attributes
 * @param[out] symlink_target   pointer to symlink buffer
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return 0 for OK, ELINK for symbolic link or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_sfirst_NG
(
    const HOSTXFS_DD *dd,
    const char *name,
    MX_DTA *dta,
    uint16_t attrib,
    char **symlink_target,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, name = \"%s\")", drv, name);

    dta->dta_drive = (char) drv;
    bool convUpper = !drv_longNames[drv] || drv_caseInsens[drv];
    pathElemToDTA8p3((const unsigned char *) name, (unsigned char *) dta->sname, convUpper);    // search pattern -> DTA
    dta->dta_name[0] = 0;                    // nothing found yet
    dta->sattr = (char) attrib;            // search attribute

    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    // Got host fd for the directory.
    // Note that an fdopendir(), followed by readdir(), advances the file
    // read pointer while walking through the directory entries. Thus,
    // we must rewind it here, because there might have been
    // Fsfirst/Fsnext operations here before.

    off_t lret = lseek(dir_fd, 0, SEEK_SET);
    if (lret < 0)
    {
        DebugWarning2("() : lseek() -> %s", strerror(errno));
    }

    // Duplicate the dir fd before opening it, otherwise it would also be
    // closed on Dclosedir().
    DebugInfo2("() - open directory from host fd %d", dir_fd);
    int dup_dir_fd = dup(dir_fd);
    DIR *dir = fdopendir(dup_dir_fd);
    if (dir == nullptr)
    {
        DebugWarning2("() : fdopendir() -> %s", strerror(errno));
        close(dup_dir_fd);
        return CConversion::host2AtariError(errno);
    }

    for (;;)
    {
        errno = 0;  // strange, but following advice in man page
        struct dirent *entry = readdir(dir);
        if (entry == nullptr)
        {
            if (errno != 0)
            {
                DebugWarning2("() : readdir() -> %s", strerror(errno));
            }
            break;  // end of directory
        }

        int match = _snext(drv, dir_fd, entry, dta, *symlink_target);
        if (match == 2)
        {
            DebugWarning2("() -> ELINK");
            return ELINK;
        }

        if (match == 0)
        {
            // directory entry matches search pattern

            //long pos = telldir(dir);
            //DebugInfo2("() : directory read position %ld", pos);

            uint32_t hash;
            dta->vRefNum = (int16_t) HostHandles::allocOpendir(dir, dup_dir_fd, getActPd(), &hash);
            dta->hash = hash;
            dta->index = 0;  // unused

            DebugInfo2("() -> E_OK");
            return E_OK;
        }
    }

    dta->sname[0] = EOS;     // invalidate DTA
    dta->hash = -1;         // just to be sure ...
    dta->vRefNum = -1;
    dta->index = -1;

    closedir(dir);  // also closes dup_dir_fd

    DebugInfo2("() -> EFILNF");
    return EFILNF;
}


/** **********************************************************************************************
 *
 * @brief Scan a directory and remember search position for following Fsnext
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory, search here
 * @param[in]  name         Search pattern in 8+3 name scheme
 * @param[out] dta          file found and internal data for Fsnext
 * @param[out] attrib       search attributes
 *
 * @return 0 for OK, ELINK for symbolic link or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_sfirst
(
    uint16_t drv,
    const MXFSDD *dd,
    const char *name,
    MX_DTA *dta,
    uint16_t attrib
)
{
    DebugInfo2("(drv = %u, name = \"%s\")", drv, name);

    dta->dta_drive = (char) drv;
    bool convUpper = !drv_longNames[drv] || drv_caseInsens[drv];
    pathElemToDTA8p3((const unsigned char *) name, (unsigned char *) dta->sname, convUpper);    // search pattern -> DTA
    dta->dta_name[0] = 0;                    // nothing found yet
    dta->sattr = (char) attrib;            // search attribute

    CHK_DRIVE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    // Got host fd for the directory.
    // Note that an fdopendir(), followed by readdir(), advances the file
    // read pointer while walking through the directory entries. Thus,
    // we must rewind it here, because there might have been
    // Fsfirst/Fsnext operations here before.

    off_t lret = lseek(dir_fd, 0, SEEK_SET);
    if (lret < 0)
    {
        DebugWarning2("() : lseek() -> %s", strerror(errno));
    }

    // Duplicate the dir fd before opening it, otherwise it would also be
    // closed on Dclosedir().
    DebugInfo2("() - open directory from host fd %d", dir_fd);
    int dup_dir_fd = dup(dir_fd);
    DIR *dir = fdopendir(dup_dir_fd);
    if (dir == nullptr)
    {
        DebugWarning2("() : fdopendir() -> %s", strerror(errno));
        close(dup_dir_fd);
        return CConversion::host2AtariError(errno);
    }

    for (;;)
    {
        errno = 0;  // strange, but following advice in man page
        struct dirent *entry = readdir(dir);
        if (entry == nullptr)
        {
            if (errno != 0)
            {
                DebugWarning2("() : readdir() -> %s", strerror(errno));
            }
            break;  // end of directory
        }

        int match = _snext(drv, dir_fd, entry, dta, nullptr);
        if (match == 0)
        {
            // directory entry matches search pattern

            //long pos = telldir(dir);
            //DebugInfo2("() : directory read position %ld", pos);

            uint32_t hash;
            dta->vRefNum = (int16_t) HostHandles::allocOpendir(dir, dup_dir_fd, getActPd(), &hash);
            dta->hash = hash;
            dta->index = 0;  // unused

            DebugInfo2("() -> E_OK");
            return E_OK;
        }
    }

    dta->sname[0] = EOS;     // invalidate DTA
    dta->hash = -1;         // just to be sure ...
    dta->vRefNum = -1;
    dta->index = -1;

    closedir(dir);  // also closes dup_dir_fd

    DebugInfo2("() -> EFILNF");
    return EFILNF;
}


/** **********************************************************************************************
 *
 * @brief For Fsnext() : scan a directory for the next matching entry
 *
 * @param[in]  dmd              Atari drive media descriptor
 * @param[out] dta              file found and internal data for Fsnext
 * @param[out] symlink_target   pointer to symlink buffer
 *
 * @return 0 for OK, ELINK for symbolic link or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_snext_NG(XFS_DMD *dmd, MX_DTA *dta, char **symlink_target)
{
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u)", drv);
    (void) dta;

    if (!dta->sname[0])
    {
        DebugWarning2("() -> ENMFIL");
        return ENMFIL;
    }

    DIR *dir;
    uint16_t snextHdl = (uint16_t) dta->vRefNum;
    int dup_fd;
    if (HostHandles::getOpendir(snextHdl, getActPd(), dta->hash, &dir, &dup_fd))
    {
        DebugWarning2("() -> EINTRN");
        return EINTRN;
    }

    for (;;)
    {
        errno = 0;  // strange, but following advice in man page
        struct dirent *entry = readdir(dir);
        if (entry == nullptr)
        {
            if (errno != 0)
            {
                DebugWarning2("() : readdir() -> %s", strerror(errno));
            }
            break;  // end of directory
        }

        int match = _snext(drv, dup_fd, entry, dta, *symlink_target);
        if (match == 2)
        {
            DebugWarning2("() -> ELINK");
            return ELINK;
        }
        if (match == 0)
        {
            //long pos = telldir(dir);
            //DebugInfo2("() : directory read position %ld", pos);
            DebugInfo2("() -> E_OK");
            return E_OK;
        }
    }

    HostHandles::closeOpendir(snextHdl, dta->hash);  // also does closedir()

    dta->sname[0] = EOS;     // invalidate DTA
    dta->hash = -1;         // just to be sure...
    dta->vRefNum = -1;
    dta->index = -1;

    DebugInfo2("() -> ENMFIL");

    return ENMFIL;
}


/** **********************************************************************************************
 *
 * @brief For Fsnext() : scan a directory for the next matching entry
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[out] dta          file found and internal data for Fsnext
 *
 * @return 0 for OK, ELINK for symbolic link or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_snext(uint16_t drv, MX_DTA *dta)
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE(drv)
    (void) dta;

    if (!dta->sname[0])
    {
        DebugWarning2("() -> ENMFIL");
        return ENMFIL;
    }

    DIR *dir;
    uint16_t snextHdl = (uint16_t) dta->vRefNum;
    int dup_fd;
    if (HostHandles::getOpendir(snextHdl, getActPd(), dta->hash, &dir, &dup_fd))
    {
        DebugWarning2("() -> EINTRN");
        return EINTRN;
    }

    for (;;)
    {
        errno = 0;  // strange, but following advice in man page
        struct dirent *entry = readdir(dir);
        if (entry == nullptr)
        {
            if (errno != 0)
            {
                DebugWarning2("() : readdir() -> %s", strerror(errno));
            }
            break;  // end of directory
        }

        int match = _snext(drv, dup_fd, entry, dta, nullptr);
        if (match == 0)
        {
            //long pos = telldir(dir);
            //DebugInfo2("() : directory read position %ld", pos);
            DebugInfo2("() -> E_OK");
            return E_OK;
        }
    }

    HostHandles::closeOpendir(snextHdl, dta->hash);  // also does closedir()

    dta->sname[0] = EOS;     // invalidate DTA
    dta->hash = -1;         // just to be sure...
    dta->vRefNum = -1;
    dta->index = -1;

    DebugInfo2("() -> ENMFIL");

    return ENMFIL;
}


/** **********************************************************************************************
 *
 * @brief Open a file and create it, if requested
 *
 * @param[out] fd               Atari File Descriptor
 * @param[in]  name             filename, can be long or 8+3
 * @param[in]  dd               directory, search here
 * @param[in]  omode            bit mask, see OM_RPERM and _ATARI_O_... bits
 * @param[out] attrib           attribute of new file in case O_CREAT bit is set
 * @param[out] symlink_target   pointer to symlink buffer
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note For historical reasons the file handle must fit to 16-bits, because the structure
 *       MAC_FD designed for MagiCMac only reserves space for a classic MacOS refNum.
 * @note The Atari part of the file system driver sets fd.mod_tdate_dirty to FALSE.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_fopen_NG
(
    HOSTXFS_FD *fd,
    const unsigned char *name,
    HOSTXFS_DD *dd,
    uint16_t omode,
    uint16_t attrib,
    char **symlink_target,
    uint8_t *addrOffset68k
)
{
    (void) attrib;
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);

    DebugInfo2("(name = \"%s\", drv = %u, omode = 0x%04x, attrib = %d)", name, drv, omode, attrib);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    int host_oflags = -1;

    if (omode & OM_RPERM)
    {
        host_oflags = O_RDONLY;
    }
    if (omode & OM_WPERM)
    {
        host_oflags = (host_oflags == O_RDONLY) ? O_RDWR : O_WRONLY;
        if (drv_readOnly[drv])
        {
            DebugInfo2("() -> EWRPRO");
            return EWRPRO;
        }
    }
    if (omode & _ATARI_O_APPEND)
    {
        if (drv_readOnly[drv])
        {
            DebugInfo2("() -> EWRPRO");
            return EWRPRO;
        }
        host_oflags |= O_APPEND;
    }
    if (omode & _ATARI_O_CREAT)
    {
        if (drv_readOnly[drv])
        {
            DebugInfo2("() -> EWRPRO");
            return EWRPRO;
        }
        host_oflags |= O_CREAT;
    }
    if (omode & _ATARI_O_TRUNC)
    {
        if (drv_readOnly[drv])
        {
            DebugInfo2("() -> EWRPRO");
            return EWRPRO;
        }
        host_oflags |= O_TRUNC;
    }
    if (omode & _ATARI_O_EXCL)
    {
        host_oflags |= O_EXCL;
    }

    /*
    so far ignore these
    #define _ATARI_O_COMPAT    0
    #define _ATARI_O_DENYRW    0x10
    #define _ATARI_O_DENYW     0x20
    #define _ATARI_O_DENYR     0x30
    #define _ATARI_O_DENYNONE  0x40
    #define _ATARI_O_EXCL      0x800
   */

    HostFD *file_hostFD = HostHandles::getFreeHostFD();
    if (file_hostFD == nullptr)
    {
        return ENHNDL;
    }

    file_hostFD->fd = openat(dir_fd, host_name, host_oflags, new_file_perm);
    if (file_hostFD->fd < 0)
    {
        DebugWarning2("() : openat(\"%s\") -> %s", host_name, strerror(errno));

        if (errno == ENOENT)
        {
            // "file not found" while following symlinks, if any.
            // check for cross-XFS symlink

            if (handleElink(dir_fd, drv, host_name, *symlink_target, nullptr))
            {
                DebugWarning2("() -> ELINK");
                return ELINK;
            }
        }

        return CConversion::host2AtariError(errno);
    }
    DebugInfo2("() - host fd %d", file_hostFD->fd);
    file_hostFD->drv = drv;     // TODO: This might be incorrect, because name can contain links, but shall not harm.

    struct stat statbuf;
    int ret = fstat(file_hostFD->fd, &statbuf);
    if (ret < 0)
    {
        close(file_hostFD->fd);
        DebugWarning2("() : fstat(\"%s\") -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }
    file_hostFD->dev = statbuf.st_dev;
    file_hostFD->ino = statbuf.st_ino;

    static const uint32_t omode_mask = OM_RPERM | OM_WPERM | OM_RDENY | OM_WDENY | OM_NOCHECK;

    hhdl = HostHandles::allocHostFD(&file_hostFD, omode & omode_mask);
    if (hhdl == 0xffff)
    {
        DebugError2("() -> EACCDN");
        return EACCDN;
    }

    fd->refnum = htobe16(hhdl);       // TODO: should be 32-bit at least and should be host-endian

    DebugInfo2("() -> %d", hhdl);
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Open a file and create it, if requested
 *
 * @param[in]  name         filename, can be long or 8+3
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory, search here
 * @param[in]  omode        bit mask, see OM_RPERM and _ATARI_O_... bits
 * @param[out] attrib       attribute of new file in case O_CREAT bit is set
 *
 * @return 16-bit file handle or 32-bit negative error code
 *
 * @note For historical reasons the file handle must fit to 16-bits, because the structure
 *       MAC_FD designed for MagiCMac only reserves space for a classic MacOS refNum.
 * @note The Atari part of the HostXFS, in particular MACXFS.S, gets the return value of
 *       this function as big-endian and stores it to the MAC_FD.
 * @note The Atari part of the file system driver sets fd.mod_tdate_dirty to FALSE.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_fopen
(
    const unsigned char *name,
    uint16_t drv,
    MXFSDD *dd,
    uint16_t omode,
    uint16_t attrib
)
{
    (void) attrib;

    DebugInfo2("(name = \"%s\", drv = %u, omode = 0x%04x, attrib = %d)", name, drv, omode, attrib);
    CHK_DRIVE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    int host_oflags = -1;

    if (omode & OM_RPERM)
    {
        host_oflags = O_RDONLY;
    }
    if (omode & OM_WPERM)
    {
        host_oflags = (host_oflags == O_RDONLY) ? O_RDWR : O_WRONLY;
        if (drv_readOnly[drv])
        {
            DebugInfo2("() -> EWRPRO");
            return EWRPRO;
        }
    }
    if (omode & _ATARI_O_APPEND)
    {
        if (drv_readOnly[drv])
        {
            DebugInfo2("() -> EWRPRO");
            return EWRPRO;
        }
        host_oflags |= O_APPEND;
    }
    if (omode & _ATARI_O_CREAT)
    {
        if (drv_readOnly[drv])
        {
            DebugInfo2("() -> EWRPRO");
            return EWRPRO;
        }
        host_oflags |= O_CREAT;
    }
    if (omode & _ATARI_O_TRUNC)
    {
        if (drv_readOnly[drv])
        {
            DebugInfo2("() -> EWRPRO");
            return EWRPRO;
        }
        host_oflags |= O_TRUNC;
    }
    if (omode & _ATARI_O_EXCL)
    {
        host_oflags |= O_EXCL;
    }

    /*
    so far ignore these
    #define _ATARI_O_COMPAT    0
    #define _ATARI_O_DENYRW    0x10
    #define _ATARI_O_DENYW     0x20
    #define _ATARI_O_DENYR     0x30
    #define _ATARI_O_DENYNONE  0x40
    #define _ATARI_O_EXCL      0x800
   */

    HostFD *file_hostFD = HostHandles::getFreeHostFD();
    if (file_hostFD == nullptr)
    {
        return ENHNDL;
    }

    file_hostFD->fd = openat(dir_fd, host_name, host_oflags, new_file_perm);
    if (file_hostFD->fd < 0)
    {
        DebugWarning2("() : openat(\"%s\") -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }
    DebugInfo2("() - host fd %d", file_hostFD->fd);
    file_hostFD->drv = drv;     // TODO: This might be incorrect, because name can contain links, but shall not harm.

    struct stat statbuf;
    int ret = fstat(file_hostFD->fd, &statbuf);
    if (ret < 0)
    {
        close(file_hostFD->fd);
        DebugWarning2("() : fstat(\"%s\") -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }
    file_hostFD->dev = statbuf.st_dev;
    file_hostFD->ino = statbuf.st_ino;

    static const uint32_t omode_mask = OM_RPERM | OM_WPERM | OM_RDENY | OM_WDENY | OM_NOCHECK;

    hhdl = HostHandles::allocHostFD(&file_hostFD, omode & omode_mask);
    if (hhdl == 0xffff)
    {
        DebugError2("() -> EACCDN");
        return EACCDN;
    }

    DebugInfo2("() -> %d", hhdl);
    return hhdl;
}


/** **********************************************************************************************
 *
 * @brief For Fdelete() - remove a file
 *
 * @param[in]  dd               directory where the file is located
 * @param[in]  name             name of file to delete
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note If the file is an alias, the alias should be removed, not the directory
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_fdelete_NG(HOSTXFS_DD *dd, const unsigned char *name, uint8_t *addrOffset68k)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE_WRITEABLE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    // with flags AT_REMOVEDIR we could remove directories, what do not want here
    if (unlinkat(dir_fd, host_name, 0))
    {
        DebugError2("() : unlinkat(\"%s\") -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Fdelete() - remove a file
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory where the file is located
 * @param[in]  name         name of file to delete
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note If the file is an alias, the alias should be removed, not the directory
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_fdelete(uint16_t drv, MXFSDD *dd, const unsigned char *name)
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE_WRITEABLE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    // with flags AT_REMOVEDIR we could remove directories, what do not want here
    if (unlinkat(dir_fd, host_name, 0))
    {
        DebugError2("() : unlinkat(\"%s\") -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Frename() and Flink() - create a hardlink or rename or move a file or folder
 *
 * @param[in]  dd_from      directory where the file or folder is located
 * @param[in]  dd_to        directory where the file or folder shall be located
 * @param[in]  name_from    name of existing file or folder
 * @param[in]  name_to      new name
 * @param[in]  mode         1: hard link, 0: move or rename
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note If the file is an alias, the alias should be moved, not the file or directory
 * @note Even if the Atari drive of source and destination differ, the host volume
 *       may be the same.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_link_NG
(
    HOSTXFS_DD *dd_from,
    HOSTXFS_DD *dd_to,
    const unsigned char *name_from,
    const unsigned char *name_to,
    uint16_t mode,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k_from, dd_from->dd_dmd)
    XFS_DMD *dmd_from = (XFS_DMD *) (addrOffset68k + dmd68k_from);
    GET_DRV_68K_CHG_WRITABLE(drv_from, dmd_from->d_drive);

    GET_PTR_NZ_68K(dmd68k_to, dd_to->dd_dmd)
    XFS_DMD *dmd_to = (XFS_DMD *) (addrOffset68k + dmd68k_to);
    GET_DRV_68K_CHG_WRITABLE(drv_to, dmd_to->d_drive);


    GET_hhdl_hostFD_dir_fd(dd_from, hhdl_from, hostFD_from, dir_fd_from)
    GET_hhdl_hostFD_dir_fd(dd_to, hhdl_to, hostFD_to, dir_fd_to)

    DebugInfo2("()");

    CONV8p3(drv_from, name_from, host_name_from)
    CONV8p3(drv_to, name_to, host_name_to)

    /*
    * Basically we can move files between two logical Atari drives residing on
    * the same host device, but we shall not do this with non-empty directories,
    * if the file name flags differ.
    * Otherwise we may e.g. move directory abc to 8+3-format ABC, but its content will NOT
    * also be converted to 8+3.
    * Thus we must prevent this situation.
    */

    if ((drv_from != drv_to) &&
        ((drv_longNames[drv_from] != drv_longNames[drv_to]) || (drv_caseInsens[drv_from] != drv_caseInsens[drv_to])))
    {
        // File name flags differ. Check if we move a directory
        struct stat statbuf;
        int res = fstatat(dir_fd_from, host_name_from, &statbuf, AT_EMPTY_PATH);
        if (res < 0)
        {
            DebugWarning2("() : fstatat(%s) -> %s", host_name_from, strerror(errno));
            return CConversion::host2AtariError(errno);
        }
        if ((statbuf.st_mode & S_IFMT) == S_IFDIR)
        {
            DebugWarning2("() : mv(\"%s\", \"%s\") prevented due to drives with different file name scheme", host_name_from, host_name_to);
            return ENSAME;
        }
    }

    if (mode != 0)
    {
        // hard link: new directory entry shall refer to same file (volume and inode)

        if (linkat(dir_fd_from, host_name_from, dir_fd_to, host_name_to, 0))
        {
            DebugError2("() : linkat(\"%s\", \"%s\") -> %s", host_name_from, host_name_to, strerror(errno));
            return CConversion::host2AtariError(errno);
        }
    }
    else
    {
        // Move or rename: old directory entry is removed, and new one is created that refers to the same file.
        // Note that this may fail with Atari error ENSAME, if e.g. source is a USB drive and destination
        // is the home directory. In this case MGCOPY will fall back to a recursive copy/delete method.

        // without RENAME_NOREPLACE, an existing file might be removed here, which we do not allow
        if (renameat2(dir_fd_from, host_name_from, dir_fd_to, host_name_to, RENAME_NOREPLACE))
        {
            DebugError2("() : renameat2(\"%s\", \"%s\") -> %s", host_name_from, host_name_to, strerror(errno));
            return CConversion::host2AtariError(errno);
        }
    }

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Frename() and Flink() - create a hardlink or rename or move a file or folder
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  name_from    name of existing file or folder
 * @param[in]  name_to      new name
 * @param[in]  dd_from      directory where the file or folder is located
 * @param[in]  dd_to        directory where the file or folder shall be located
 * @param[in]  mode         1: hard link, 0: move or rename
 * @param[in]  dst_drv      Atari drive where the file or folder shall be located
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note If the file is an alias, the alias should be moved, not the file or directory
 * @note Even if the Atari drive of source and destination differ, the host volume
 *       may be the same.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_link
(
    uint16_t drv,
    const unsigned char *name_from,
    const unsigned char *name_to,
    MXFSDD *dd_from,
    MXFSDD *dd_to,
    uint16_t mode,
    uint16_t dst_drv
)
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE_WRITEABLE(drv)
    CHK_DRIVE_WRITEABLE(dst_drv)

    GET_hhdl_hostFD_dir_fd(dd_from, hhdl_from, hostFD_from, dir_fd_from)
    GET_hhdl_hostFD_dir_fd(dd_to, hhdl_to, hostFD_to, dir_fd_to)

    CONV8p3(drv, name_from, host_name_from)
    CONV8p3(dst_drv, name_to, host_name_to)

    /*
    * Basically we can move files between two logical Atari drives residing on
    * the same host device, but we shall not do this with non-empty directories,
    * if the file name flags differ.
    * Otherwise we may e.g. move directory abc to 8+3-format ABC, but its content will NOT
    * also be converted to 8+3.
    * Thus we must prevent this situation.
    */

    if ((drv != dst_drv) &&
        ((drv_longNames[drv] != drv_longNames[dst_drv]) || (drv_caseInsens[drv] != drv_caseInsens[dst_drv])))
    {
        // File name flags differ. Check if we move a directory
        struct stat statbuf;
        int res = fstatat(dir_fd_from, host_name_from, &statbuf, AT_EMPTY_PATH);
        if (res < 0)
        {
            DebugWarning2("() : fstatat(%s) -> %s", host_name_from, strerror(errno));
            return CConversion::host2AtariError(errno);
        }
        if ((statbuf.st_mode & S_IFMT) == S_IFDIR)
        {
            DebugWarning2("() : mv(\"%s\", \"%s\") prevented due to drives with different file name scheme", host_name_from, host_name_to);
            return ENSAME;
        }
    }

    if (mode != 0)
    {
        // hard link: new directory entry shall refer to same file (volume and inode)

        if (linkat(dir_fd_from, host_name_from, dir_fd_to, host_name_to, 0))
        {
            DebugError2("() : linkat(\"%s\", \"%s\") -> %s", host_name_from, host_name_to, strerror(errno));
            return CConversion::host2AtariError(errno);
        }
    }
    else
    {
        // Move or rename: old directory entry is removed, and new one is created that refers to the same file.
        // Note that this may fail with Atari error ENSAME, if e.g. source is a USB drive and destination
        // is the home directory. In this case MGCOPY will fall back to a recursive copy/delete method.

        // without RENAME_NOREPLACE, an existing file might be removed here, which we do not allow
        if (renameat2(dir_fd_from, host_name_from, dir_fd_to, host_name_to, RENAME_NOREPLACE))
        {
            DebugError2("() : renameat2(\"%s\", \"%s\") -> %s", host_name_from, host_name_to, strerror(errno));
            return CConversion::host2AtariError(errno);
        }
    }

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Helper for xfs_xattr(), dev_ioctl(FSTAT) and Fsfirst/next
 *
 * @param[in]  pstat        host stat data
 * @param[out] p_ast_mode   xattr mode or nullptr
 *
 * @return Atari attrib flag
 *
 ************************************************************************************************/
uint16_t CHostXFS::statbuf2attrib(const struct stat *pstat, uint16_t *p_ast_mode)
{
    uint16_t ast_mode = pstat->st_mode & 0777;    // copy rwx bits
    uint16_t attr = 0;
    switch(pstat->st_mode & S_IFMT)
    {
        case S_IFBLK:  ast_mode |= 0; break;              // block device
        case S_IFCHR:  ast_mode |= _ATARI_S_IFCHR; break; // character device
        case S_IFDIR:  ast_mode |= _ATARI_S_IFDIR;
                       attr |= F_SUBDIR; break;           // directory
        case S_IFIFO:  ast_mode |= _ATARI_S_IFIFO; break; // FIFO/pipe
        case S_IFLNK:  ast_mode |= _ATARI_S_IFLNK; break; // symlink
        case S_IFREG:  ast_mode |= _ATARI_S_IFREG; break; // regular file
        case S_IFSOCK: ast_mode |= 0; break;              // socket
        default:       ast_mode |= 0; break;              // unknown
    }
    if (!(pstat->st_mode & __S_IWRITE))
    {
        attr |= F_RDONLY;
    }

    if (p_ast_mode != nullptr)
    {
        *p_ast_mode = ast_mode;
    }

    return attr;
}


/** **********************************************************************************************
 *
 * @brief Helper for xfs_xattr() and dev_ioctl(FSTAT)
 *
 * @param[in]  pstat        host stat data
 * @param[out] pxattr       structure to be filled
 *
 ************************************************************************************************/
void CHostXFS::statbuf2xattr(XATTR *pxattr, const struct stat *pstat)
{
    uint16_t ast_mode;
    uint16_t attr = statbuf2attrib(pstat, &ast_mode);
    uint16_t uid = pstat->st_uid;
    uint16_t gid = pstat->st_gid;
    if ((uid != pstat->st_uid) || (gid != pstat->st_gid))
    {
        DebugWarning2("() -- uid or gid overflow, set to zero");
        uid = 0;
        gid = 0;
    }
    uint16_t nlink = pstat->st_nlink;
    if (nlink != pstat->st_nlink)
    {
        DebugWarning2("() -- nlink overflow, set to 65535");
        nlink = 65535;
    }
    uint16_t dev = pstat->st_dev;
    if (dev != pstat->st_dev)
    {
        static int warned = 0;
        if (!warned)
        {
            DebugWarning2("() -- dev overflow, set to zero - NO MORE WARNINGS");
            warned = 1;
        }
        dev = 0;
    }
    uint32_t index = pstat->st_ino;
    if (index != pstat->st_ino)
    {
        DebugWarning2("() -- index overflow, set to zero");
        index = 0;
    }
    pxattr->mode = htobe16(ast_mode);
    pxattr->index = htobe32(index);
    pxattr->dev = htobe16(dev);
    pxattr->reserved1 = htobe16(0);
    pxattr->nlink = htobe16(nlink);
    pxattr->uid = htobe16(uid);
    pxattr->gid = htobe16(gid);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wtype-limits"      // suppress compiler warning for 32-bit target
    if (pstat->st_size >= 0x100000000)
    {
        DebugWarning2("() -- file size > 4 GB, shown as zero length");
        pxattr->size = 0;
    }
    else
    {
        pxattr->size = htobe32((uint32_t) pstat->st_size);
    }
#pragma GCC diagnostic pop
    pxattr->blksize = htobe32(pstat->st_blksize);  // TODO: check overflow
    pxattr->nblocks = htobe32(pstat->st_blocks);  // TODO: check overflow

    uint16_t time, date;
    CConversion::hostDateToDosDate(pstat->st_mtim.tv_sec, &time, &date);
    pxattr->mtime = htobe16(time);
    pxattr->mdate = htobe16(date);
    CConversion::hostDateToDosDate(pstat->st_atim.tv_sec, &time, &date);
    pxattr->atime = htobe16(time);
    pxattr->adate = htobe16(date);
    CConversion::hostDateToDosDate(pstat->st_ctim.tv_sec, &time, &date);
    pxattr->ctime = htobe16(time);
    pxattr->cdate = htobe16(date);

    pxattr->attr = htobe16(attr);
    pxattr->reserved2 = 0;
    pxattr->reserved3[0] = 0;
    pxattr->reserved3[1] = 0;
}


/** **********************************************************************************************
 *
 * @brief For Fxattr() - get information about a file without opening it
 *
 * @param[in]  dd           directory, search here
 * @param[in]  name         filename, can be long or 8+3
 * @param[out] xattr        structure to be filled
 * @param[in]  mode         0: follow symlinks, otherwise do not follow
 * @param[out] symlink_target    pointer to symlink buffer
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_xattr_NG
(
   HOSTXFS_DD *dd,
   const unsigned char *name,
   XATTR *xattr,
   uint16_t mode,
   char **symlink_target,
   uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(name = \"%s\", drv = %u, mode = %d)", name, drv, mode);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    int flags = AT_EMPTY_PATH;
    if (mode)
    {
        flags |= AT_SYMLINK_NOFOLLOW;
    }

#ifdef __APPLE__
    // macOS cannot deal with empty path?!?
    if ((mode == 0) && (host_name != nullptr) && (strlen(host_name) == 0))
    {
        host_name[0] = '.';
        host_name[1] = '\0';
    }
#endif

    struct stat statbuf;

    int res = fstatat(dir_fd, host_name, &statbuf, flags);
    if (res < 0)
    {
        DebugWarning2("() : fstatat(%s) -> %s", host_name, strerror(errno));
        if ((errno == ENOENT) && (mode == 0))
        {
            // "file not found" while following symlinks, if any.
            // check for cross-XFS symlink

            if (handleElink(dir_fd, drv, host_name, *symlink_target, nullptr))
            {
                DebugWarning2("() -> ELINK");
                return ELINK;
            }
        }

        memset(xattr, 0, sizeof(*xattr));
        return CConversion::host2AtariError(errno);
    }
    statbuf2xattr(xattr, &statbuf);

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Fxattr() - get information about a file without opening it
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory, search here
 * @param[in]  name         filename, can be long or 8+3
 * @param[out] xattr        structure to be filled
 * @param[in]  mode         0: follow symlinks, otherwise do not follow
 *
 * @return E_OK or 32-bit negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_xattr
(
    uint16_t drv,
    MXFSDD *dd,
    const unsigned char *name,
    XATTR *xattr,
    uint16_t mode
)
{
    DebugInfo2("(name = \"%s\", drv = %u, mode = %d)", name, drv, mode);
    CHK_DRIVE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    int flags = AT_EMPTY_PATH;
    if (mode)
    {
        flags |= AT_SYMLINK_NOFOLLOW;
    }

#ifdef __APPLE__
    // macOS cannot deal with empty path?!?
    if ((mode == 0) && (host_name != nullptr) && (strlen(host_name) == 0))
    {
        host_name[0] = '.';
        host_name[1] = '\0';
    }
#endif

    struct stat statbuf;
    int res = fstatat(dir_fd, host_name, &statbuf, flags);
    if (res < 0)
    {
        DebugWarning2("() : fstatat(%s) -> %s", host_name, strerror(errno));
        memset(xattr, 0, sizeof(*xattr));
        return CConversion::host2AtariError(errno);
    }
    statbuf2xattr(xattr, &statbuf);

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Fattrib() - get or set information about a file without opening it
 *
 * @param[in]  drv              Atari drive number 0..25
 * @param[in]  dd               directory, search here
 * @param[in]  name             filename, can be long or 8+3
 * @param[in]  rwflag           0: read, otherwise: write
 * @param[in]  attr             attribute to write if rwflag > 0
 * @param[out] symlink_target          pointer to symlink buffer
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note Contrary to Fxattr(), this old function ALWAYS follows symbolic links.
 *
 * @note We can set or reset the F_RDONLY atribute, but nothing else. Contrary to the Atari,
 *       this should also work on folders.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_attrib_NG
(
    HOSTXFS_DD *dd,
    const unsigned char *name,
    uint16_t rwflag,
    uint16_t attr,
    char **symlink_target,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, name = %s, rwflag = %u, attr = %u)", drv, name, rwflag, attr);
    if (rwflag && drv_readOnly[drv])
    {
        return EWRPRO;
    }

    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    struct stat statbuf;
    int res = fstatat(dir_fd, host_name, &statbuf, AT_EMPTY_PATH);
    if (res < 0)
    {
        DebugWarning2("() : fstatat() -> %s", strerror(errno));

        if (errno == ENOENT)
        {
            // "file not found" while following symlinks, if any.
            // check for cross-XFS symlink

            if (handleElink(dir_fd, drv, host_name, *symlink_target, nullptr))
            {
                DebugWarning2("() -> ELINK");
                return ELINK;
            }
        }

        return CConversion::host2AtariError(errno);
    }

    uint16_t old_attr = 0;
    if  ((statbuf.st_mode & S_IFMT) == S_IFDIR)
    {
        old_attr |= F_SUBDIR;
    }
    if (!(statbuf.st_mode & __S_IWRITE))
    {
        old_attr |= F_RDONLY;
    }
    DebugInfo2("() : current attribute is 0x%02x", old_attr);

    if (rwflag)
    {
        mode_t old_perm = statbuf.st_mode & 07777;  // extract permissions
        mode_t new_perm = old_perm;
        if (attr & F_RDONLY)
        {
            // write-protect, i.e. clear "write by owner" permission
            new_perm &= ~S_IWUSR;
        }
        else
        {
            // write-allow, i.e. add "write by owner" permission
            new_perm |= S_IWUSR;
        }

        if (old_perm != new_perm)
        {
            // write-protect file or folder or un-write-protect it
            if (fchmodat(dir_fd, host_name, new_perm, 0))
            {
                DebugWarning2("() : fchmodat(%s) -> %s", host_name, strerror(errno));
                return CConversion::host2AtariError(errno);
            }
        }
        else
        {
            DebugWarning2("() attributes unchanged or not supported");
        }
    }

    DebugInfo2("() -> %u", old_attr);
    return old_attr;
}


/** **********************************************************************************************
 *
 * @brief For Fattrib() - get or set information about a file without opening it
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory, search here
 * @param[in]  name         filename, can be long or 8+3
 * @param[in]  rwflag       0: read, otherwise: write
 * @param[in]  attr         attribute to write if rwflag > 0
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note We can set or reset the F_RDONLY atribute, but nothing else. Contrary to the Atari,
 *       this should also work on folders.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_attrib(uint16_t drv, MXFSDD *dd, const unsigned char *name, uint16_t rwflag, uint16_t attr)
{
    DebugInfo2("(drv = %u, name = %s, rwflag = %u, attr = %u)", drv, name, rwflag, attr);
    CHK_DRIVE(drv)
    if (rwflag && drv_readOnly[drv])
    {
        return EWRPRO;
    }

    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    struct stat statbuf;
    int res = fstatat(dir_fd, host_name, &statbuf, AT_EMPTY_PATH);
    if (res < 0)
    {
        DebugWarning2("() : fstatat() -> %s", strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    uint16_t old_attr = 0;
    if  ((statbuf.st_mode & S_IFMT) == S_IFDIR)
    {
        old_attr |= F_SUBDIR;
    }
    if (!(statbuf.st_mode & __S_IWRITE))
    {
        old_attr |= F_RDONLY;
    }
    DebugInfo2("() : current attribute is 0x%02x", old_attr);

    if (rwflag)
    {
        mode_t old_perm = statbuf.st_mode & 07777;  // extract permissions
        mode_t new_perm = old_perm;
        if (attr & F_RDONLY)
        {
            // write-protect, i.e. clear "write by owner" permission
            new_perm &= ~S_IWUSR;
        }
        else
        {
            // write-allow, i.e. add "write by owner" permission
            new_perm |= S_IWUSR;
        }

        if (old_perm != new_perm)
        {
            // write-protect file or folder or un-write-protect it
            if (fchmodat(dir_fd, host_name, new_perm, 0))
            {
                DebugWarning2("() : fchmodat(%s) -> %s", host_name, strerror(errno));
                return CConversion::host2AtariError(errno);
            }
        }
        else
        {
            DebugWarning2("() attributes unchanged or not supported");
        }
    }

    DebugInfo2("() -> %u", old_attr);
    return old_attr;
}


/** **********************************************************************************************
 *
 * @brief For Fchown() - change owner id and group id for file or folder
 *
 * @param[in]  dd           directory, search here
 * @param[in]  name         filename or directory name, can be long or 8+3
 * @param[in]  uid          new user id
 * @param[in]  gid          new group id
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note We could implement that, but an emulator should not do things like this.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_fchown_NG
(
    HOSTXFS_DD *dd,
    const unsigned char *name,
    uint16_t uid, uint16_t gid,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG_WRITABLE(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, name = %s)", drv, name);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    #if 0
    if ((uid == 0) || (gid == 0))
    {
        DebugWarning2("() : invalid uid %u or gid %u", uid, gid);
        return EACCDN;
    }

    // TODO: shall we follow symbolic links here? We might change the flags then.
    if (fchownat(dir_fd, host_name, uid, gid, 0))
    {
        DebugWarning2("() : fchownat(%s) -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }
    #else
    (void) dir_fd;
    (void) host_name;
    (void) uid;
    (void) gid;
    #endif

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Fchown() - change owner id and group id for file or folder
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory, search here
 * @param[in]  name         filename or directory name, can be long or 8+3
 * @param[in]  uid          new user id
 * @param[in]  gid          new group id
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note We could implement that, but an emulator should not do things like this.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_fchown(uint16_t drv, MXFSDD *dd, const unsigned char *name,
                    uint16_t uid, uint16_t gid)
{
    DebugInfo2("(drv = %u, name = %s)", drv, name);
    CHK_DRIVE_WRITEABLE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    #if 0
    if ((uid == 0) || (gid == 0))
    {
        DebugWarning2("() : invalid uid %u or gid %u", uid, gid);
        return EACCDN;
    }

    // TODO: shall we follow symbolic links here? We might change the flags then.
    if (fchownat(dir_fd, host_name, uid, gid, 0))
    {
        DebugWarning2("() : fchownat(%s) -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }
    #else
    (void) dir_fd;
    (void) host_name;
    (void) uid;
    (void) gid;
    #endif

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Fchmod() - change access mode for file or folder
 *
 * @param[in]  dd           directory, search here
 * @param[in]  name         filename or directory name, can be long or 8+3
 * @param[in]  fmode        new mode
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note The bits are same for Atari and Unix/Linux. Here, we support all 12 bits, although
 *       the Atari documentation only mentions the lower 9.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_fchmod_NG
(
    HOSTXFS_DD *dd,
    const unsigned char *name,
    uint16_t fmode,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG_WRITABLE(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, name = %s)", drv, name);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    fmode &= 07777;
    if (fchmodat(dir_fd, host_name, fmode, 0))
    {
        DebugWarning2("() : fchmodat(%s) -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Fchmod() - change access mode for file or folder
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory, search here
 * @param[in]  name         filename or directory name, can be long or 8+3
 * @param[in]  fmode        new mode
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note The bits are same for Atari and Unix/Linux. Here, we support all 12 bits, although
 *       the Atari documentation only mentions the lower 9.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_fchmod(uint16_t drv, MXFSDD *dd, const unsigned char *name, uint16_t fmode)
{
    DebugInfo2("(drv = %u, name = %s)", drv, name);
    CHK_DRIVE_WRITEABLE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    fmode &= 07777;
    if (fchmodat(dir_fd, host_name, fmode, 0))
    {
        DebugWarning2("() : fchmodat(%s) -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dcreate() - create directory
 *
 * @param[in]  dd               directory, create the new one here
 * @param[in]  name             new directory name, can be long or 8+3
 * @param[in]  mode             (ignored)
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dcreate_NG
(
    HOSTXFS_DD *dd,
    const unsigned char *name,
    uint16_t mode,
    uint8_t *addrOffset68k
)
{
    (void) mode;
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG_WRITABLE(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, name = %s)", drv, name);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    // create directory with rwxrwxrwx access, which will then be ANDed with umask
    if (mkdirat(dir_fd, host_name, 0777) < 0)
    {
        DebugError2("() : openat(\"%s\") -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dcreate() - create directory
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory, create the new one here
 * @param[in]  name         new directory name, can be long or 8+3
 *
 * @return E_OK or 32-bit negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dcreate(uint16_t drv, MXFSDD *dd, const unsigned char *name)
{
    DebugInfo2("(drv = %u, name = %s)", drv, name);
    CHK_DRIVE_WRITEABLE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    // create directory with rwxrwxrwx access, which will then be ANDed with umask
    if (mkdirat(dir_fd, host_name, 0777) < 0)
    {
        DebugError2("() : openat(\"%s\") -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Ddelete() - remove directory
 *
 * @param[in]  dd               directory to delete
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note If the directory is an alias, the alias should be removed, not the directory
 * @note The DD will be released by a following xfs_freeDD().
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_ddelete_NG(HOSTXFS_DD *dd, uint8_t *addrOffset68k)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG_WRITABLE(drv, dmd->d_drive);
    DebugInfo2("(drv = %u)", drv);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    // We cannot remove the directory via its DD or fd, instead we need a path
    char pathbuf[1024];
    INT32 aret = xfs_DD2hostPath_NG(dd, pathbuf, sizeof(pathbuf) - 1);
    if (aret != E_OK)
    {
        DebugError2("() -> %d", aret);
        return aret;
    }

    // Note that we shall not try to free the hostFD here, instead we
    // expect an xfs_freeDD() call from the MagiC DOS kernel.

    if (rmdir(pathbuf))
    {
        DebugWarning2("() : rmdir(\"%s\") -> %s (%d)", pathbuf, strerror(errno), errno);
        return CConversion::host2AtariError(errno);
    }

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Ddelete() - remove directory
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory to delete
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note If the directory is an alias, the alias should be removed, not the directory
 * @note The DD will be released by a following xfs_freeDD().
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_ddelete(uint16_t drv, MXFSDD *dd)
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE_WRITEABLE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    // We cannot remove the directory via its DD or fd, instead we need a path
    char pathbuf[1024];
    INT32 aret = xfs_DD2hostPath(dd, pathbuf, sizeof(pathbuf) - 1);
    if (aret != E_OK)
    {
        DebugError2("() -> %d", aret);
        return aret;
    }

    // Note that we shall not try to free the hostFD here, instead we
    // expect an xfs_freeDD() call from the MagiC DOS kernel.

    if (rmdir(pathbuf))
    {
        DebugWarning2("() : rmdir(\"%s\") -> %s (%d)", pathbuf, strerror(errno), errno);
        return CConversion::host2AtariError(errno);
    }

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Get host directory path, provides functionality for Dgetpath() and Ddelete()
 *
 * @param[in] dd        Atari directory descriptor
 * @param[in] pathbuf   buffer for host path
 * @param[in] bufsiz    buffer size
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_DD2hostPath_NG(HOSTXFS_DD *dd, char *pathbuf, uint16_t bufsiz)
{
    DebugInfo2("()");

    pathbuf[0] = '\0';      // in case of error...
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    // get host path from directory file descriptor
    INT32 aret = hostFd2Path(dir_fd, pathbuf, bufsiz);

    DebugInfo2("() -> \"%s\"", pathbuf);
    return aret;
}


/** **********************************************************************************************
 *
 * @brief Get host directory path, provides functionality for Dgetpath() and Ddelete()
 *
 * @param[in] dd        Atari directory descriptor
 * @param[in] pathbuf   buffer for host path
 * @param[in] bufsiz    buffer size
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_DD2hostPath(MXFSDD *dd, char *pathbuf, uint16_t bufsiz)
{
    DebugInfo2("()");

    pathbuf[0] = '\0';      // in case of error...
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    // get host path from directory file descriptor
    INT32 aret = hostFd2Path(dir_fd, pathbuf, bufsiz);

    DebugInfo2("() -> \"%s\"", pathbuf);
    return aret;
}


/** **********************************************************************************************
 *
 * @brief Get directory path, provides functionality for Dgetpath()
 *
 * @param[in] dd                Atari directory descriptor
 * @param[in] buf               buffer for directory name
 * @param[in] bufsiz            buffer size
 * @param[in] addrOffset68k     Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_DD2name_NG
(
    HOSTXFS_DD *dd,
    char *buf,
    uint16_t bufsiz,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, dd->dirID = %u)", drv, dd->dirID);
    buf[0] = '\0';      // in case of error...

    if (bufsiz < 64)
    {
        return EPTHOV;
    }

    // first get host path ...
    char pathbuf[1024];
    INT32 aret = xfs_DD2hostPath_NG(dd, pathbuf, sizeof(pathbuf) - 1);
    if (aret < 0)
    {
        DebugError2("() -> %d", aret);
        return aret;
    }

    // ... then convert host path to Atari path
    const char *atari_root = drv_host_path[drv];
    int rootlen = strlen(atari_root);
    int pathlen = strlen(pathbuf);
    // root must be prefix of our path
    if ((pathlen < rootlen) || strncmp(atari_root, pathbuf, rootlen))
    {
        DebugError2("() : cannot convert host path %s to Atari drive %c:", pathbuf, drv + 'A');
        return EINTRN;
    }
    const char *atari_path = pathbuf + rootlen;
    if (atari_path[0] == '/')
    {
        atari_path++;
    }
    if (strlen(atari_path) + 1 > bufsiz)
    {
        DebugWarning2("() : buffer too small");
        return EPTHOV;
    }

    char *p = buf;
    /* it seems that we may not precede the drive here
    *p++ = 'A' + drv;
    *p++ = ':';
    *p++ = '\\';
    bufsiz -= 3;
    */
    *p++ = '\\';
    bufsiz -= 1;
    hostFnameToAtariFname(atari_path, (unsigned char *) p, bufsiz);
    DebugInfo2("() -> \"%s\"", buf);

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Get directory path, provides functionality for Dgetpath()
 *
 * @param[in] drv       Atari drive number 0..31
 * @param[in] dd        Atari directory descriptor
 * @param[in] buf       buffer for directory name
 * @param[in] bufsiz    buffer size
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_DD2name(uint16_t drv, MXFSDD *dd, char *buf, uint16_t bufsiz)
{
    DebugInfo2("(drv = %u, dd->dirID = %u)", drv, dd->dirID);
    buf[0] = '\0';      // in case of error...
    CHK_DRIVE(drv)

    if (bufsiz < 64)
    {
        return EPTHOV;
    }

    // first get host path ...
    char pathbuf[1024];
    INT32 aret = xfs_DD2hostPath(dd, pathbuf, sizeof(pathbuf) - 1);
    if (aret < 0)
    {
        DebugError2("() -> %d", aret);
        return aret;
    }

    // ... then convert host path to Atari path
    const char *atari_root = drv_host_path[drv];
    int rootlen = strlen(atari_root);
    int pathlen = strlen(pathbuf);
    // root must be prefix of our path
    if ((pathlen < rootlen) || strncmp(atari_root, pathbuf, rootlen))
    {
        DebugError2("() : cannot convert host path %s to Atari drive %c:", pathbuf, drv + 'A');
        return EINTRN;
    }
    const char *atari_path = pathbuf + rootlen;
    if (atari_path[0] == '/')
    {
        atari_path++;
    }
    if (strlen(atari_path) + 1 > bufsiz)
    {
        DebugWarning2("() : buffer too small");
        return EPTHOV;
    }

    char *p = buf;
    /* it seems that we may not precede the drive here
    *p++ = 'A' + drv;
    *p++ = ':';
    *p++ = '\\';
    bufsiz -= 3;
    */
    *p++ = '\\';
    bufsiz -= 1;
    hostFnameToAtariFname(atari_path, (unsigned char *) p, bufsiz);
    DebugInfo2("() -> \"%s\"", buf);

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dopendir(), open a directory for reading, with long name support
 *
 * @param[out] dirh             directory handle, to be used by Dreaddir() etc.
 * @param[in]  drv              Atari drive number 0..31
 * @param[in]  dd               Atari directory descriptor
 * @param[in]  tosflag          0: long names with 4 bytes inode, >0: filenames in 8+3 and without inode
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 * @note Symbolic links already have been resolved in path2DD (hopefully...)
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dopendir_NG
(
    HOSTXFS_DHD *dirh,
    HOSTXFS_DD *dd,
    uint16_t tosflag,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, tosflag = %d)", drv, tosflag);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    off_t lret = lseek(dir_fd, 0, SEEK_SET);    // necessary if directory has been scanned before?
    if (lret < 0)
    {
        DebugWarning2("() : lseek() -> %s", strerror(errno));
    }
    DebugInfo2("() - open directory from host dir_fd %d", dir_fd);
    int dup_dir_fd = dup(dir_fd);
    DIR *dir = fdopendir(dup_dir_fd);
    if (dir == nullptr)
    {
        DebugWarning2("() : fdopendir() -> %s", strerror(errno));
        close(dup_dir_fd);
        return CConversion::host2AtariError(errno);
    }

    uint32_t hash;
    dirh->hostDirHdl = (uint16_t) HostHandles::allocOpendir(dir, dup_dir_fd, getActPd(), &hash);
    dirh->tosflag = tosflag;
    dirh->hash = hash;

    DebugInfo2("() -> E_OK");

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dopendir(), open a directory for reading, with long name support
 *
 * @param[out] dirh      directory handle, to be used by Dreaddir() etc.
 * @param[in]  drv       Atari drive number 0..31
 * @param[in]  dd        Atari directory descriptor
 * @param[in]  tosflag   0: long names with 4 bytes inode, >0: filenames in 8+3 and without inode
 *
 * @return E_OK or negative error code
 *
 * @note Symbolic links already have been resolved in path2DD (hopefully...)
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dopendir
(
    HOST_DIRHANDLE *dirh,
    uint16_t drv,
    MXFSDD *dd,
    uint16_t tosflag
)
{
    DebugInfo2("(drv = %u, tosflag = %d)", drv, tosflag);
    CHK_DRIVE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    off_t lret = lseek(dir_fd, 0, SEEK_SET);    // necessary if directory has been scanned before?
    if (lret < 0)
    {
        DebugWarning2("() : lseek() -> %s", strerror(errno));
    }
    DebugInfo2("() - open directory from host dir_fd %d", dir_fd);
    int dup_dir_fd = dup(dir_fd);
    DIR *dir = fdopendir(dup_dir_fd);
    if (dir == nullptr)
    {
        DebugWarning2("() : fdopendir() -> %s", strerror(errno));
        close(dup_dir_fd);
        return CConversion::host2AtariError(errno);
    }

    uint32_t hash;
    dirh->hostDirHdl = (uint16_t) HostHandles::allocOpendir(dir, dup_dir_fd, getActPd(), &hash);
    dirh->tosflag = tosflag;
    dirh->hash = hash;

    DebugInfo2("() -> E_OK");

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For D(x)readdir(), read a directory, with long name support
 *
 * @param[in]  dirh             directory handle from Dopendir()
 * @param[in]  bufsiz           buffer size for name and, if requested, i-node
 * @param[out] buf              buffer for name and, if requested, i-node
 * @param[out] xattr            file information for Dxreaddir(), is nullptr for Dreaddir()
 * @param[out] xr               error code from Fxattr()
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 * @note If the directory had been opened in 8+3 mode, long filenames are ignored,
 *       and no preceding 4-bytes inode will be stored to buffer.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dreaddir_NG
(
    HOSTXFS_DHD *dirh,
    uint16_t bufsiz,
    unsigned char *buf,
    XATTR *xattr,
    INT32_BE *xr,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dirh->dhd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, bufsiz = %u)", drv, bufsiz);

    if ((dirh == nullptr) || (dirh->hostDirHdl == 0xffff))
    {
        DebugWarning2("() -> EIHNDL");
        return EIHNDL;
    }

    // AAAAAAAA.BBB occupies exactly 13 bytes, including "." and end-of-string
    if ((dirh->tosflag) && (bufsiz < 13))
    {
        DebugWarning2("() : name buffer is too small for 8+3, ignore all entries");
        return ATARIERR_ERANGE;
    }

    DIR *dir;
    uint16_t snextHdl = dirh->hostDirHdl;
    int dir_fd;
    if (HostHandles::getOpendir(snextHdl, getActPd(), dirh->hash, &dir, &dir_fd))
    {
        DebugWarning2("() -> EINTRN");
        return EINTRN;
    }

    INT32 atari_err = E_OK;
    INT32 atari_stat_err = E_OK;

    for (;;)
    {
        errno = 0;  // strange, but following advice in man page
        struct dirent *entry = readdir(dir);
        if (entry == nullptr)
        {
            if (errno != 0)
            {
                DebugWarning2("() : readdir() -> %s", strerror(errno));
            }
            atari_err = ENMFIL;
            break;  // end of directory
        }

        if (dirh->tosflag)
        {
            if (hostFnameToAtariFname8p3(entry->d_name, (unsigned char *) buf, drv_caseInsens[drv]))
            {
                DebugWarning2("() : filename \"%s\" does not fit to 8+3 scheme", entry->d_name);
                continue;   // filename was shortened, so it was too long for 8+3
            }
        }

        if (xattr != nullptr)
        {
            struct stat statbuf;
            int ret = fstatat(dir_fd, entry->d_name, &statbuf, AT_SYMLINK_NOFOLLOW);
            if (ret >= 0)
            {
                statbuf2xattr(xattr, &statbuf);
            }
            else
            {
                DebugWarning2("() : fstat(\"%s\") -> %s", entry->d_name, strerror(errno));
                atari_stat_err = CConversion::host2AtariError(errno);
            }
        }

        DebugInfo2("() - found \"%s\"", entry->d_name);

        if (dirh->tosflag == 0)
        {
            // buf needs space for 4 bytes i-node plus filename plus NUL byte
            uint32_t a_ino = htobe32((uint32_t) entry->d_ino);  // there is no suitable reduction from 64-bit to 32-bit
            memcpy(buf, &a_ino, 4);
            buf += 4;
            bufsiz -= 4;
        }
        if (hostFnameToAtariFname(entry->d_name, buf, bufsiz))
        {
            // overflow
            DebugError2("() : buffer size %u too small => ERANGE", bufsiz);
            atari_err = ATARIERR_ERANGE;
        }

        break;
    }

    if (xr != nullptr)
    {
        *xr = htobe32(atari_stat_err);
    }
    return atari_err;
}


/** **********************************************************************************************
 *
 * @brief For D(x)readdir(), read a directory, with long name support
 *
 * @param[in]  dirh      directory handle from Dopendir()
 * @param[in]  drv       Atari drive number 0..31
 * @param[in]  bufsiz    buffer size for name and, if requested, i-node
 * @param[out] buf       buffer for name and, if requested, i-node
 * @param[out] xattr     file information for Dxreaddir(), is nullptr for Dreaddir()
 * @param[out] xr        error code from Fxattr()
 *
 * @return E_OK or negative error code
 *
 * @note If the directory had been opened in 8+3 mode, long filenames are ignored,
 *       and no preceding 4-bytes inode will be stored to buffer.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dreaddir
(
    HOST_DIRHANDLE *dirh,
    uint16_t drv,
    uint16_t bufsiz,
    unsigned char *buf,
    XATTR *xattr,
    INT32 *xr
)
{
    DebugInfo2("(drv = %u, bufsiz = %u)", drv);
    CHK_DRIVE(drv)

    if ((dirh == nullptr) || (dirh->hostDirHdl == 0xffff))
    {
        DebugWarning2("() -> EIHNDL");
        return EIHNDL;
    }

    // AAAAAAAA.BBB occupies exactly 13 bytes, including "." and end-of-string
    if ((dirh->tosflag) && (bufsiz < 13))
    {
        DebugWarning2("() : name buffer is too small for 8+3, ignore all entries");
        return ATARIERR_ERANGE;
    }

    DIR *dir;
    uint16_t snextHdl = dirh->hostDirHdl;
    int dir_fd;
    if (HostHandles::getOpendir(snextHdl, getActPd(), dirh->hash, &dir, &dir_fd))
    {
        DebugWarning2("() -> EINTRN");
        return EINTRN;
    }

    INT32 atari_err = E_OK;
    INT32 atari_stat_err = E_OK;

    for (;;)
    {
        errno = 0;  // strange, but following advice in man page
        struct dirent *entry = readdir(dir);
        if (entry == nullptr)
        {
            if (errno != 0)
            {
                DebugWarning2("() : readdir() -> %s", strerror(errno));
            }
            atari_err = ENMFIL;
            break;  // end of directory
        }

        if (dirh->tosflag)
        {
            if (hostFnameToAtariFname8p3(entry->d_name, (unsigned char *) buf, drv_caseInsens[drv]))
            {
                DebugWarning2("() : filename \"%s\" does not fit to 8+3 scheme", entry->d_name);
                continue;   // filename was shortened, so it was too long for 8+3
            }
        }

        if (xattr != nullptr)
        {
            struct stat statbuf;
            int ret = fstatat(dir_fd, entry->d_name, &statbuf, AT_SYMLINK_NOFOLLOW);
            if (ret >= 0)
            {
                statbuf2xattr(xattr, &statbuf);
            }
            else
            {
                DebugWarning2("() : fstat(\"%s\") -> %s", entry->d_name, strerror(errno));
                atari_stat_err = CConversion::host2AtariError(errno);
            }
        }

        DebugInfo2("() - found \"%s\"", entry->d_name);

        if (dirh->tosflag == 0)
        {
            // buf needs space for 4 bytes i-node plus filename plus NUL byte
            uint32_t a_ino = htobe32((uint32_t) entry->d_ino);  // there is no suitable reduction from 64-bit to 32-bit
            memcpy(buf, &a_ino, 4);
            buf += 4;
            bufsiz -= 4;
        }
        if (hostFnameToAtariFname(entry->d_name, buf, bufsiz))
        {
            // overflow
            DebugError2("() : buffer size %u too small => ERANGE", bufsiz);
            atari_err = ATARIERR_ERANGE;
        }

        break;
    }

    if (xr != nullptr)
    {
        *xr = htobe32(atari_stat_err);
    }
    return atari_err;
}


/** **********************************************************************************************
 *
 * @brief For Drewinddir(), set read pointer back to the beginning of the directory
 *
 * @param[in]  dirh      directory handle from Dopendir()
 * @param[in]  drv       Atari drive number 0..31
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_drewinddir_NG(HOSTXFS_DHD *dirh, uint8_t *addrOffset68k)
{
    GET_PTR_NZ_68K(dmd68k, dirh->dhd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u)", drv);

    if ((dirh == nullptr) || (dirh->hostDirHdl == 0xffff))
    {
        DebugWarning2("() -> EIHNDL");
        return EIHNDL;
    }

    DIR *dir;
    uint16_t snextHdl = dirh->hostDirHdl;
    int dir_fd;
    if (HostHandles::getOpendir(snextHdl, getActPd(), dirh->hash, &dir, &dir_fd))
    {
        DebugWarning2("s() -> EINTRN");
        dirh->hostDirHdl = -1;
        return EINTRN;
    }

    rewinddir(dir);

    DebugInfo2("() -> E_OK");

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Drewinddir(), set read pointer back to the beginning of the directory
 *
 * @param[in]  dirh      directory handle from Dopendir()
 * @param[in]  drv       Atari drive number 0..31
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_drewinddir(HOST_DIRHANDLE *dirh, uint16_t drv)
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE(drv)

    if ((dirh == nullptr) || (dirh->hostDirHdl == 0xffff))
    {
        DebugWarning2("() -> EIHNDL");
        return EIHNDL;
    }

    DIR *dir;
    uint16_t snextHdl = dirh->hostDirHdl;
    int dir_fd;
    if (HostHandles::getOpendir(snextHdl, getActPd(), dirh->hash, &dir, &dir_fd))
    {
        DebugWarning2("s() -> EINTRN");
        dirh->hostDirHdl = -1;
        return EINTRN;
    }

    rewinddir(dir);

    DebugInfo2("() -> E_OK");

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dclosedir(), close the directory handle
 *
 * @param[in]  dirh             directory handle from Dopendir()
 * @param[in]  drv              Atari drive number 0..31
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dclosedir_NG(HOSTXFS_DHD *dirh, uint8_t *addrOffset68k)
{
    GET_PTR_NZ_68K(dmd68k, dirh->dhd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u)", drv);

    if ((dirh == nullptr) || (dirh->hostDirHdl == 0xffff))
    {
        DebugWarning2("() -> EIHNDL");
        return EIHNDL;
    }

    DIR *dir;
    uint16_t snextHdl = dirh->hostDirHdl;
    int dir_fd;
    if (HostHandles::getOpendir(snextHdl, getActPd(), dirh->hash, &dir, &dir_fd))
    {
        DebugWarning2("() -> EINTRN");
        dirh->hostDirHdl = -1;
        return EINTRN;
    }

    HostHandles::closeOpendir(snextHdl, dirh->hash);  // also does closedir()
    dirh->hostDirHdl = -1;

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dclosedir(), close the directory handle
 *
 * @param[in]  dirh      directory handle from Dopendir()
 * @param[in]  drv       Atari drive number 0..31
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dclosedir(HOST_DIRHANDLE *dirh, uint16_t drv)
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE(drv)

    if ((dirh == nullptr) || (dirh->hostDirHdl == 0xffff))
    {
        DebugWarning2("() -> EIHNDL");
        return EIHNDL;
    }

    DIR *dir;
    uint16_t snextHdl = dirh->hostDirHdl;
    int dir_fd;
    if (HostHandles::getOpendir(snextHdl, getActPd(), dirh->hash, &dir, &dir_fd))
    {
        DebugWarning2("() -> EINTRN");
        dirh->hostDirHdl = -1;
        return EINTRN;
    }

    HostHandles::closeOpendir(snextHdl, dirh->hash);  // also does closedir()
    dirh->hostDirHdl = -1;

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dpathconf(), get information about the path
 *
 * @param[in]  dd               Atari directory descriptor
 * @param[in]  which            sub-function code
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 * @note which =
 *        -1:   max. legal value for n in Dpathconf(n)
 *         0:   internal limit on the number of open files
 *         1:   max. number of links to a file
 *         2:   max. length of a full path name
 *         3:   max. length of an individual file name
 *         4:   number of bytes that can be written atomically
 *         5:   information about file name truncation
 *              0 = File names are never truncated; if the file name in any system call affecting
 *                  this directory exceeds the maximum length (returned by mode 3), then the
 *                  error value ERANGE is returned from that system call.
 *
 *              1 = File names are automatically truncated to the maximum length.
 *
 *              2 = File names are truncated according to DOS rules, i.e. to a
 *                  maximum 8 character base name and a maximum 3 character extension.
 *         6:   0 = case sensitive
 *              1 = not case sensitive, always uppercase
 *              2 = not case sensitive, uppercase and lowercase
 *         7:   Information about supported attributes and modes
 *         8:   information about valid fields in in XATTR
 *
 *      If any  of these items are unlimited, then 0x7fffffffL is
 *      returned.
 *
 * @note Symbolic links already have been resolved in path2DD (hopefully...)
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dpathconf_NG(HOSTXFS_DD *dd, uint16_t which, uint8_t *addrOffset68k)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, which = %u)", drv, which);

    switch(which)
    {
        case DP_MAXREQ:      return DP_XATTRFIELDS ;
        case DP_IOPEN:       return 100;    // ???
        case DP_MAXLINKS:    return 1;
        case DP_PATHMAX:     return 128;
        case DP_NAMEMAX:     return (drv_longNames[drv]) ? 63 : 12;     // TODO: why 63? Configurable?
        case DP_ATOMIC:      return 512;    // ???
        case DP_TRUNC:       return (drv_longNames[drv]) ? DP_AUTOTRUNC : DP_DOSTRUNC;
        case DP_CASE:        return (drv_longNames[drv]) ? ((drv_caseInsens[drv]) ? DP_CASEINSENS : DP_CASESENS) : DP_CASECONV;
        case DP_MODEATTR:    return F_RDONLY + F_SUBDIR + F_ARCHIVE + F_HIDDEN +
                                    DP_FT_DIR + DP_FT_REG + DP_FT_LNK;
        case DP_XATTRFIELDS: return DP_INDEX + DP_DEV + DP_NLINK + DP_BLKSIZE +
                                    DP_SIZE + DP_NBLOCKS + DP_CTIME + DP_MTIME;
    }
    return EINVFN;
}


/** **********************************************************************************************
 *
 * @brief For Dpathconf(), get information about the path
 *
 * @param[in]  drv       Atari drive number 0..31
 * @param[in]  dd        Atari directory descriptor
 * @param[in]  which     sub-function code
 *
 * @return E_OK or negative error code
 *
 * @note which =
 *        -1:   max. legal value for n in Dpathconf(n)
 *         0:   internal limit on the number of open files
 *         1:   max. number of links to a file
 *         2:   max. length of a full path name
 *         3:   max. length of an individual file name
 *         4:   number of bytes that can be written atomically
 *         5:   information about file name truncation
 *              0 = File names are never truncated; if the file name in any system call affecting
 *                  this directory exceeds the maximum length (returned by mode 3), then the
 *                  error value ERANGE is returned from that system call.
 *
 *              1 = File names are automatically truncated to the maximum length.
 *
 *              2 = File names are truncated according to DOS rules, i.e. to a
 *                  maximum 8 character base name and a maximum 3 character extension.
 *         6:   0 = case sensitive
 *              1 = not case sensitive, always uppercase
 *              2 = not case sensitive, uppercase and lowercase
 *         7:   Information about supported attributes and modes
 *         8:   information about valid fields in in XATTR
 *
 *      If any  of these items are unlimited, then 0x7fffffffL is
 *      returned.
 *
 * @note Symbolic links already have been resolved in path2DD (hopefully...)
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dpathconf(uint16_t drv, MXFSDD *dd, uint16_t which)
{
    DebugInfo2("(drv = %u, which = %u)", drv, which);

    (void) dd;
    switch(which)
    {
        case DP_MAXREQ:      return DP_XATTRFIELDS ;
        case DP_IOPEN:       return 100;    // ???
        case DP_MAXLINKS:    return 1;
        case DP_PATHMAX:     return 128;
        case DP_NAMEMAX:     return (drv_longNames[drv]) ? 63 : 12;     // TODO: why 63? Configurable?
        case DP_ATOMIC:      return 512;    // ???
        case DP_TRUNC:       return (drv_longNames[drv]) ? DP_AUTOTRUNC : DP_DOSTRUNC;
        case DP_CASE:        return (drv_longNames[drv]) ? ((drv_caseInsens[drv]) ? DP_CASEINSENS : DP_CASESENS) : DP_CASECONV;
        case DP_MODEATTR:    return F_RDONLY + F_SUBDIR + F_ARCHIVE + F_HIDDEN +
                                    DP_FT_DIR + DP_FT_REG + DP_FT_LNK;
        case DP_XATTRFIELDS: return DP_INDEX + DP_DEV + DP_NLINK + DP_BLKSIZE +
                                    DP_SIZE + DP_NBLOCKS + DP_CTIME + DP_MTIME;
    }
    return EINVFN;
}


/** **********************************************************************************************
 *
 * @brief For Dfree(), get volume usage information
 *
 * @param[in]  dd               Atari directory descriptor
 * @param[out] data             free,total,secsiz,clsiz
 * @param[in]  addrOffset68k    Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 * @note Symbolic links already have been resolved in path2DD (hopefully...)
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dfree_NG(HOSTXFS_DD *dd, UINT32_BE data[4], uint8_t *addrOffset68k)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u)", drv);

    struct statvfs buf;
    if (statvfs(drv_host_path[drv], &buf) != 0)
    {
        return CConversion::host2AtariError(errno);
    }

    //
    // saturate 32-bit unsigned overflow
    // (type conversion for 32-bit hosts)
    //

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wtype-limits"      // suppress compiler warning for 32-bit target
    uint32_t num_free_blocks  = (buf.f_bavail >= 0x100000000) ? -1 : (uint32_t) buf.f_bavail;
    uint32_t num_total_blocks = (buf.f_blocks >= 0x100000000) ? -1 : (uint32_t) buf.f_blocks;
    uint32_t block_size       = (buf.f_frsize >= 0x100000000) ? -1 : (uint32_t) buf.f_frsize;
#pragma GCC diagnostic pop

    if (block_size == 0)
    {
        DebugError2("() -- Host blocksize reported as zero. Assume 512.");
        block_size = 512;
    }

    if (buf.f_bavail > num_free_blocks)
    {
        DebugWarning2("() -- number of free blocks saturated from %llu to %u", buf.f_bavail, num_free_blocks);
    }
    if (buf.f_blocks > num_total_blocks)
    {
        DebugWarning2("() -- number of total blocks saturated from %llu to %u", buf.f_blocks, num_total_blocks);
    }

    data[0] = htobe32(num_free_blocks);     // # free blocks
    data[1] = htobe32(num_total_blocks);    // # total blocks
    data[2] = htobe32(block_size);          // sector size in bytes
    data[3] = htobe32(1);                   // sectors per cluster

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dfree(), get volume usage information
 *
 * @param[in]  drv       Atari drive number 0..31
 * @param[in]  dirID     host directory id
 * @param[out] data      free,total,secsiz,clsiz
 *
 * @return E_OK or negative error code
 *
 * @note Symbolic links already have been resolved in path2DD (hopefully...)
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dfree(uint16_t drv, INT32 dirID, UINT32 data[4])
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE(drv)
    (void) dirID;

    struct statvfs buf;
    if (statvfs(drv_host_path[drv], &buf) != 0)
    {
        return CConversion::host2AtariError(errno);
    }

    //
    // saturate 32-bit unsigned overflow
    //

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wtype-limits"      // suppress compiler warning for 32-bit target
    uint32_t num_free_blocks  = (buf.f_bavail >= 0x100000000) ? -1 : (uint32_t) buf.f_bavail;
    uint32_t num_total_blocks = (buf.f_blocks >= 0x100000000) ? -1 : (uint32_t) buf.f_blocks;
    uint32_t block_size       = (buf.f_frsize >= 0x100000000) ? -1 : (uint32_t) buf.f_frsize;
#pragma GCC diagnostic pop

    if (block_size == 0)
    {
        DebugError2("() -- Host blocksize reported as zero. Assume 512.");
        block_size = 512;
    }

    if (buf.f_bavail > num_free_blocks)
    {
        DebugWarning2("() -- number of free blocks saturated from %llu to %u", buf.f_bavail, num_free_blocks);
    }
    if (buf.f_blocks > num_total_blocks)
    {
        DebugWarning2("() -- number of total blocks saturated from %llu to %u", buf.f_blocks, num_total_blocks);
    }

    data[0] = htobe32(num_free_blocks);     // # free blocks
    data[1] = htobe32(num_total_blocks);    // # total blocks
    data[2] = htobe32(block_size);          // sector size in bytes
    data[3] = htobe32(1);                   // sectors per cluster

    DebugInfo2("() -> E_OK");
    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dwritelabel() - write volume name
 *
 * @param[in]  dd               directory on this drive, might be ignored
 * @param[in]  name             new volume name
 * @param[in]  addrOffset68k    host address of 68k memory
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note This does not make much sense for the Host XFS, so we do not support it.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_wlabel_NG(HOSTXFS_DD *dd, const unsigned char *name, uint8_t *addrOffset68k)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG_WRITABLE(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, name = %s)", drv, name);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    (void) dd;
    (void) name;

    DebugInfo2("() -> EACCDN");
    return EACCDN;
}


/** **********************************************************************************************
 *
 * @brief For Dwritelabel() - write volume name
 *
 * @param[in]  drv          Atari drive number 0..25
 * @param[in]  dd           directory on this drive, might be ignored
 *
 * @return E_OK or 32-bit negative error code
 *
 * @note This does not make much sense for the Host XFS, so we do not support it.
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_wlabel(uint16_t drv, MXFSDD *dd, const unsigned char *name)
{
    DebugInfo2("(drv = %u, name = %s)", drv, name);
    CHK_DRIVE_WRITEABLE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    (void) dd;
    (void) name;

    DebugInfo2("() -> EACCDN");
    return EACCDN;
}


/** **********************************************************************************************
 *
 * @brief For Dreadlabel(), get volume name
 *
 * @param[in]  dd        Atari directory descriptor, usually for "X:\"
 * @param[out] buf       buffer for name
 * @param[in]  bufsiz    size of name buffer, including zero byte
 * @param[in]  addrOffset68k    host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_rlabel_NG(HOSTXFS_DD *dd, unsigned char *buf, uint16_t bufsiz, uint8_t *addrOffset68k)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, bufsize = %u)", drv, bufsiz);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    const char *atari_name = drv_atari_name[drv];
    if (atari_name != nullptr)
    {
        if (bufsiz < strlen(atari_name) + 1)
        {
            return ATARIERR_ERANGE;
        }
        strcpy((char *) buf, atari_name);
    }
    else
    {
        if (bufsiz < 12)
        {
            return ATARIERR_ERANGE;
        }
        sprintf((char *) buf, "HOSTXFS.%u", drv);
    }

    DebugInfo2("() -> \"%s\"", buf);

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dreadlabel(), get volume name
 *
 * @param[in]  drv       Atari drive number 0..31
 * @param[in]  dd        Atari directory descriptor, usually for "X:\"
 * @param[out] name      buffer for name
 * @param[in]  bufsiz    size of name buffer, including zero byte
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_rlabel(uint16_t drv, MXFSDD *dd, unsigned char *name, uint16_t bufsiz)
{
    DebugInfo2("(drv = %u, bufsize = %u)", drv, bufsiz);
    CHK_DRIVE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    const char *atari_name = drv_atari_name[drv];
    if (atari_name != nullptr)
    {
        if (bufsiz < strlen(atari_name) + 1)
        {
            return ATARIERR_ERANGE;
        }
        strcpy((char *) name, atari_name);
    }
    else
    {
        if (bufsiz < 12)
        {
            return ATARIERR_ERANGE;
        }
        sprintf((char *) name, "HOSTXFS.%u", drv);
    }

    DebugInfo2("() -> \"%s\"", name);

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Fsymlink(), create a symbolic link with name "to" that links to "name" in "dd"
 *
 * @param[in]  dd               Atari directory descriptor where the new symlink shall be located
 * @param[in]  name             name for a symlink file to be created
 * @param[out] target           file or folder, hopefully existing, but does not have to
 * @param[in]  addrOffset68k    host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_symlink_NG
(
    HOSTXFS_DD *dd,
    const unsigned char *name,
    const unsigned char *target,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG_WRITABLE(drv, dmd->d_drive);
    DebugInfo2("(drv = %u)", drv);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    CONV8p3(drv, name, host_name)

    // convert Atari path to host path
    char host_target[1024];
    int ret = atariPath2HostPath((const unsigned char *) target, drv, host_target, sizeof(host_target));
    if (ret < 0)
    {
        // buffer overflow
        return EINTRN;
    }
    if (ret > 0)
    {
        DebugWarning2("() : cannot convert Atari path \"%s\" to host path, leaving unchanged", target);
    }

    if (symlinkat(host_target, dir_fd, host_name))
    {
        DebugError2("() : symlinkat(\"%s\", \"%s\") -> %s", host_name, target, strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Fsymlink(), create a symbolic link with name "to" that links to "name" in "dd"
 *
 * @param[in]  drv       Atari drive number 0..31
 * @param[in]  dd        Atari directory descriptor where the new symlink shall be located
 * @param[in]  name      name for a symlink file to be created
 * @param[out] target    file or folder, hopefully existing, but does not have to
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_symlink(uint16_t drv, MXFSDD *dd, const unsigned char *name, const unsigned char *target)
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE_WRITEABLE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    CONV8p3(drv, name, host_name)

    // convert Atari path to host path
    char host_target[1024];
    int ret = atariPath2HostPath((const unsigned char *) target, drv, host_target, sizeof(host_target));
    if (ret < 0)
    {
        // buffer overflow
        return EINTRN;
    }
    if (ret > 0)
    {
        DebugWarning2("() : cannot convert Atari path \"%s\" to host path, leaving unchanged", target);
    }

    if (symlinkat(host_target, dir_fd, host_name))
    {
        DebugError2("() : symlinkat(\"%s\", \"%s\") -> %s", host_name, target, strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Freadlink(), get the destination a symbolic link is pointing to
 *
 * @param[in]  dd               Atari directory descriptor
 * @param[in]  name             name of existing symbolic link
 * @param[out] buf              read buffer
 * @param[in]  bufsiz           size of read buffer
 * @param[in]  addrOffset68k    host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_readlink_NG
(
    HOSTXFS_DD *dd,
    const unsigned char *name,
    unsigned char *buf,
    uint16_t bufsiz,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u, name = \"%s\")", drv, name);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    CONV8p3(drv, name, host_name)

    INT32 atariErr = readAtariSymlink(dir_fd, drv, host_name, buf, bufsiz);
    return atariErr;
}


/** **********************************************************************************************
 *
 * @brief For Freadlink(), get the destination a symbolic link is pointing to
 *
 * @param[in]  drv       Atari drive number 0..31
 * @param[in]  dd        Atari directory descriptor
 * @param[in]  name      name of existing symbolic link
 * @param[out] buf       read buffer
 * @param[in]  bufsiz    size of read buffer
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_readlink
(
    uint16_t drv,
    MXFSDD *dd,
    const unsigned char *name,
    unsigned char *buf,
    uint16_t bufsiz
)
{
    DebugInfo2("(drv = %u, name = \"%s\")", drv, name);
    CHK_DRIVE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)

    CONV8p3(drv, name, host_name)

    char host_target[1024];
    int nbytes = readlinkat(dir_fd, host_name, host_target, sizeof(host_target) - 1);
    if (nbytes < 0)
    {
        DebugError2("() : readlinkat(\"%s\") -> %s", host_name, strerror(errno));
        return CConversion::host2AtariError(errno);
    }
    host_target[nbytes] = '\0';
    if (nbytes == sizeof(host_target) - 1)
    {
        DebugWarning2("() : The symlink target probably was truncated: \"%s\"", host_target);
    }

    // convert host path to Atari path
    DebugWarning2("() -- host target: %s", host_target);
    if (hostPath2AtariPath(host_target, drv, (unsigned char *) buf, bufsiz) < 0)
    {
        DebugError2("() : cannot convert host path \"%s\" to Atari path", host_target);
        if (bufsiz < strlen(host_target) + 1)
        {
            return ATARIERR_ERANGE;  // buffer too small
        }
        strcpy((char *) buf, host_target);   // just copy host path
    }
    DebugWarning2("() -- Atari target: %s", buf);

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief For Dcntl(), various operations on files or folders referenced by path
 *
 * @param[in]  dd               Atari directory descriptor
 * @param[in]  name             name of existing file or folder or symbolic link
 * @param[in]  cmd              sub-command
 * @param[in]  pArg             command specific parameters
 * @param[in]  addrOffset68k    host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 * @note Supports FUTIME and FSTAT
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dcntl_NG
(
    HOSTXFS_DD *dd,
    const unsigned char *name,
    uint16_t cmd,
    void *pArg,
    uint8_t *addrOffset68k
)
{
    GET_PTR_NZ_68K(dmd68k, dd->dd_dmd)
    XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
    GET_DRV_68K_CHG(drv, dmd->d_drive);
    DebugInfo2("(drv = %u)", drv);
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    (void) addrOffset68k;

    struct stat statbuf;
    if ((cmd == FUTIME) || (cmd == FSTAT))
    {
        if (!pArg)
        {
            return EINVFN;
        }
        int res = fstatat(dir_fd, host_name, &statbuf, AT_EMPTY_PATH);
        if (res < 0)
        {
            DebugWarning2("() : fstatat(\"%s\") -> %s", host_name, strerror(errno));
            return CConversion::host2AtariError(errno);
        }
    }

    switch(cmd)
    {
        case FUTIME:
        {
            struct XATTR temp;
            statbuf2xattr(&temp, &statbuf);
            struct mutimbuf *mutim = (struct mutimbuf *) pArg;
            mutim->acdate = temp.adate;
            mutim->actime = temp.atime;
            mutim->moddate = temp.mdate;
            mutim->modtime = temp.mtime;
            return E_OK;
        }

        case FSTAT:
            statbuf2xattr((XATTR *) pArg, &statbuf);
            return E_OK;

        // modern, 64-bit replacement for Dfree()
        case DCNTL_FS_USAGE:
        {
            struct statvfs buf;
            if (statvfs(drv_host_path[drv], &buf) != 0)
            {
                return CConversion::host2AtariError(errno);
            }

            struct fs_usage *pfsu = (struct fs_usage *) pArg;
            pfsu->blocksize = htobe32((uint32_t) buf.f_frsize);
            pfsu->blocks = htobe64(buf.f_blocks);
            pfsu->free_blocks = htobe64(buf.f_bavail);
            pfsu->inodes = htobe64(buf.f_files);
            pfsu->free_inodes = htobe64(buf.f_ffree);

            return E_OK;
        }

        case DCNTL_VFAT_CNFFLN:
            return EINVFN;      // only relevant for (V)FAT

        case DCNTL_MX_KER_DRVSTAT:
        {
            INT16_BE *args = (INT16_BE *) pArg;
            uint16_t arg0 = be16toh(args[0]);
            uint16_t arg1 = be16toh(args[1]);
            if (arg0 == 0)
            {
                return ((arg1 < NDRIVES) && drv_host_path[arg1] != nullptr) ? E_OK : EDRIVE;
            }
            else
            {
                return EINVFN;
            }
            break;
        }

        case DCNTL_MX_KER_XFSNAME:
            strcpy((char *) pArg, "HOST_XFS");
            return E_OK;

        default:
            DebugWarning2("() : unsupported command 0x%04x for \"%s\"", cmd, name);
            return EINVFN;
    }

    return EINVFN;
}


/** **********************************************************************************************
 *
 * @brief For Dcntl(), various operations on files or folders referenced by path
 *
 * @param[in]  drv              Atari drive number 0..31
 * @param[in]  dd               Atari directory descriptor
 * @param[in]  name             name of existing file or folder or symbolic link
 * @param[in]  cmd              sub-command
 * @param[in]  pArg             command specific parameters
 * @param[in]  addrOffset68k    host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 * @note Supports FUTIME and FSTAT
 *
 ************************************************************************************************/
INT32 CHostXFS::xfs_dcntl
(
    uint16_t drv,
    MXFSDD *dd,
    const unsigned char *name,
    uint16_t cmd,
    void *pArg,
    uint8_t *addrOffset68k
)
{
    DebugInfo2("(drv = %u)", drv);
    CHK_DRIVE(drv)
    GET_hhdl_hostFD_dir_fd(dd, hhdl, hostFD, dir_fd)
    CONV8p3(drv, name, host_name)

    (void) addrOffset68k;

    struct stat statbuf;
    if ((cmd == FUTIME) || (cmd == FSTAT))
    {
        if (!pArg)
        {
            return EINVFN;
        }
        int res = fstatat(dir_fd, host_name, &statbuf, AT_EMPTY_PATH);
        if (res < 0)
        {
            DebugWarning2("() : fstatat(\"%s\") -> %s", host_name, strerror(errno));
            return CConversion::host2AtariError(errno);
        }
    }

    switch(cmd)
    {
        case FUTIME:
        {
            struct XATTR temp;
            statbuf2xattr(&temp, &statbuf);
            struct mutimbuf *mutim = (struct mutimbuf *) pArg;
            mutim->acdate = temp.adate;
            mutim->actime = temp.atime;
            mutim->moddate = temp.mdate;
            mutim->modtime = temp.mtime;
            return E_OK;
        }

        case FSTAT:
            statbuf2xattr((XATTR *) pArg, &statbuf);
            return E_OK;

        // modern, 64-bit replacement for Dfree()
        case DCNTL_FS_USAGE:
        {
            struct statvfs buf;
            if (statvfs(drv_host_path[drv], &buf) != 0)
            {
                return CConversion::host2AtariError(errno);
            }

            struct fs_usage *pfsu = (struct fs_usage *) pArg;
            pfsu->blocksize = htobe32((uint32_t) buf.f_frsize);
            pfsu->blocks = htobe64(buf.f_blocks);
            pfsu->free_blocks = htobe64(buf.f_bavail);
            pfsu->inodes = htobe64(buf.f_files);
            pfsu->free_inodes = htobe64(buf.f_ffree);

            return E_OK;
        }

        case DCNTL_VFAT_CNFFLN:
            return EINVFN;      // only relevant for (V)FAT

        case DCNTL_MX_KER_DRVSTAT:
        {
            INT16_BE *args = (INT16_BE *) pArg;
            uint16_t arg0 = be16toh(args[0]);
            uint16_t arg1 = be16toh(args[1]);
            if (arg0 == 0)
            {
                return ((arg1 < NDRIVES) && drv_host_path[arg1] != nullptr) ? E_OK : EDRIVE;
            }
            else
            {
                return EINVFN;
            }
            break;
        }

        case DCNTL_MX_KER_XFSNAME:
            strcpy((char *) pArg, "HOST_XFS");
            return E_OK;

        default:
            DebugWarning2("() : unsupported command 0x%04x for \"%s\"", cmd, name);
            return EINVFN;
    }

    return EINVFN;
}


/*************************************************************/
/******************** File Driver ****************************/
/*************************************************************/


/// Helper to get the host file handle
#define GET_hhdl_AND_fd \
    uint32_t hhdl = be16toh(f->refnum); \
    HostFD *hostFD = HostHandles::getHostFD(hhdl); \
    if (hostFD == nullptr) \
    { \
        return EINTRN; \
    } \
    int fd = hostFD->fd; \
    if (fd < 0) \
    { \
        DebugError("invalid file handle"); \
        return EIHNDL; \
    }


/** **********************************************************************************************
 *
 * @brief decrement reference counter and close an open file, if zero
 *
 * @param[in] f      file descriptor
 *
 * @return E_OK or negative error code
 *
 * @note Decrementing the reference counter was extracted from the MagiC kernel for
 *       historical reasons. MagicMac used to flush the file whenever it was closed.
 *
 * @note Like in MagicMac(X) and AtariX, changing file modification time and date is done
 *       here deferred, not directory on dev_datime(). This function is used by the Atari
 *       when copying files with preserving modification dates. Here, also access date is
 *       updated to modification date.
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_close(HOSTXFS_FD *f)
{
    DebugInfo2("(fd = 0x%0x)", f);

    // decrement reference counter
    uint16_t refcnt = be16toh(f->fd_refcnt);
    if (refcnt <= 0)
    {
        DebugError2("() -- invalid file refcnt");
        return EINTRN;
    }
    refcnt--;
    f->fd_refcnt = htobe16(refcnt);

    INT32 aret = E_OK;

    if (refcnt == 0)
    {
        GET_hhdl_AND_fd

        // change date and time, if modified by dev_datime()
        if (f->mod_tdate_dirty)
        {
            // get host path from file descriptor
            char pathbuf[1024];
            aret = hostFd2Path(fd, pathbuf, sizeof(pathbuf));
            if (aret == E_OK)
            {
                struct utimbuf utim;
                CConversion::dosDateToHostDate(f->mod_time, f->mod_date, &utim.actime);
                CConversion::dosDateToHostDate(f->mod_time, f->mod_date, &utim.modtime);
                if (utime(pathbuf, &utim))
                {
                    DebugWarning2("() : utime(\"%s\") -> %s", pathbuf, strerror(errno));
                    aret = CConversion::host2AtariError(errno);
                }
            }
            f->mod_tdate_dirty = 0;
        }
        HostHandles::freeHostFD(hostFD);     // also closes hostFD->fd
    }

    return aret;
}


/** **********************************************************************************************
 *
 * @brief read from an open file
 *
 * @param[in]  f      file descriptor
 * @param[in]  count  number of bytes to read
 * @param[out] buf    destination buffer
 *
 * @return bytes read or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_read(HOSTXFS_FD *f, int32_t count, char *buf)
{
    GET_hhdl_AND_fd
    DebugInfo2("(fd = 0x%0x, count = %d) - host fd = %d", f, count, fd);

    ssize_t bytes = read(fd, buf, count);
    if (bytes < 0)
    {
        DebugWarning2("() : read() -> %s", strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    if (bytes > 0x7fffffff)
    {
        DebugError("file too large");
        return ATARIERR_ERANGE;
    }

    DebugInfo2("() => %d", (int32_t) bytes);
    return (int32_t) bytes;
}


/** **********************************************************************************************
 *
 * @brief write to an open file
 *
 * @param[in]  f      file descriptor
 * @param[in]  count  number of bytes to write
 * @param[out] buf    source buffer
 *
 * @return bytes read or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_write(HOSTXFS_FD *f, INT32 count, const char *buf)
{
    GET_hhdl_AND_fd
    DebugInfo2("(fd = 0x%0x, count = %d) - host fd = %d", f, count, fd);

    ssize_t bytes = write(fd, buf, count);
    if (bytes < 0)
    {
        DebugWarning2("() : write() -> %s", strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    if (bytes > 0x7fffffff)
    {
        DebugError("file too large");
        return ATARIERR_ERANGE;
    }

    DebugInfo2("() => %d", (int32_t) bytes);
    return (int32_t) bytes;
}


/** **********************************************************************************************
 *
 * @brief For Finstat() and Foutstat() - get read or write status of an open file
 *
 * @param[in]  f       file descriptor
 * @param[in]  unsel   (remnants of original MagiCMac's asynchronous I/O)
 * @param[in]  rwflag  0: get read status, 1: get write status
 * @param[in]  apcode  (remnants of original MagiCMac's asynchronous I/O)
 *
 * @return 1 or 0 or negative error code
 * @retval 1  file can be written to respectively read from
 * @retval 0  end-of-file for reading, or file is full or write proteced
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_stat(HOSTXFS_FD *f, void *unsel, uint16_t rwflag, INT32 apcode)
{
    GET_hhdl_AND_fd
    DebugInfo2("(fd = 0x%0x, rwflag = %d) - host fd = %d", f, rwflag, fd);
    (void) unsel;
    (void) apcode;

    if (rwflag)
    {
        // TODO: check if file was opened for reading only!
        return 1;   // we can always write
    }
    else
    {
        off_t curr_pos = lseek(fd, 0, SEEK_CUR);    // get current position
        if (curr_pos < 0)
        {
            DebugError2("() : lseek() -> %s", strerror(errno));
            return CConversion::host2AtariError(errno);
        }
        off_t len = lseek(fd, 0, SEEK_END);    // move to end
        if (len < 0)
        {
            DebugError2("() : lseek() -> %s", strerror(errno));
            return CConversion::host2AtariError(errno);
        }
        (void) lseek(fd, curr_pos, SEEK_SET);    // move to previous position
        return (curr_pos < len) ? 1 : 0;
    }
}


/** **********************************************************************************************
 *
 * @brief Set read and write position of an open file
 *
 * @param[in] f     file descriptor
 * @param[in] pos   position
 * @param[in] mode  seek mode (0=SET/1=CUR/2=END)
 *
 * @return absolute file position or negative error code
 *
 * @note The seek mode is the same in Atari and Unix.
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_seek(HOSTXFS_FD *f, int32_t pos, uint16_t mode)
{
    GET_hhdl_AND_fd
    DebugInfo2("(fd = 0x%0x, pos = %d) - host fd = %d", f, pos, fd);

    if (mode > 3)
    {
        DebugError2("() - invalid seek mode");
        return EINVFN;
    }

    off_t offs = lseek(fd, pos, mode);
    if (offs < 0)
    {
        DebugWarning2("() : lseek() -> %s", strerror(errno));
        return CConversion::host2AtariError(errno);
    }

    if (offs > 0x7fffffff)
    {
        DebugError2("() - file too large");
        return ATARIERR_ERANGE;
    }

    DebugInfo2("() => %d", (int32_t) offs);
    return (int32_t) offs;
}


/** **********************************************************************************************
 *
 * @brief For Fdatime() - get or set timestamps of an open file
 *
 * @param[in] f       file descriptor
 * @param[in] d       date and time
 * @param[in] rwflag  1: change, 0: get
 *
 * @return E_OK or negative error code
 *
 * @note Like in MagicMac(X) and AtariX, we cannot change the timestamps here, but store
 *       them in the file descriptor, so that they can be applied after the file has
 *       been closed.
 * @note We only allow timestamp changes if the file was opend with write permission,
 *       so we can block changes on write-protected drives.
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_datime(HOSTXFS_FD *f, UINT16 d[2], uint16_t rwflag)
{
    DebugInfo2("(f = 0x%0x, rwflag = %d)", f, rwflag);
    uint16_t time, date;

    if (rwflag)
    {
        if (be16toh(f->fd_mode) & OM_WPERM)
        {
            // remember for later, when we close the file
            f->mod_time = be16toh(d[0]);
            f->mod_date = be16toh(d[1]);
            //DebugWarning2("() -- f->mod_time = 0x%04x, f->mod_date = 0x%04x", f->mod_time, f->mod_date);
            f->mod_tdate_dirty = 1;
            return E_OK;
        }
        else
        {
            DebugError2("() - attempt to change date/time on a read-only opened file");
            return EACCDN;
        }
    }
    else
    if (f->mod_tdate_dirty)
    {
        // already changed
        time = f->mod_time;
        date = f->mod_date;
    }
    else
    {
        GET_hhdl_AND_fd
        struct stat statbuf;
        int res = fstat(fd, &statbuf);
        if (res < 0)
        {
            DebugWarning2("() : fstat() -> %s", strerror(errno));
            return CConversion::host2AtariError(errno);
        }
        CConversion::hostDateToDosDate(statbuf.st_mtim.tv_sec, &time, &date);
    }

    d[0] = htobe16(time);
    d[1] = htobe16(date);

    return E_OK;
}


/** **********************************************************************************************
 *
 * @brief Various operations on open files
 *
 * @param[in]  f     file descriptor
 * @param[in]  cmd   sub-command
 * @param[out] buf   depending on command
 *
 * @return absolute file position or negative error code
 *
 * @note The seek mode is the same in Atari and Unix.
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_ioctl(HOSTXFS_FD *f, uint16_t cmd, void *buf)
{
    DebugInfo2("(fd = 0x%0x, cmd = %d/0x%04x)", f, cmd, cmd);

    GET_hhdl_AND_fd

    switch(cmd)
    {
        case FSTAT:
        {
            if (buf == nullptr)
            {
                return EINVFN;
            }
            struct stat statbuf;
            int res = fstat(fd, &statbuf);
            if (res < 0)
            {
                DebugWarning2("() : fstat() -> %s", strerror(errno));
            }
            XATTR *pxattr = (XATTR *) buf;
            statbuf2xattr(pxattr, &statbuf);
            return E_OK;
            break;
        }

        case FUTIME:
        {
            if (buf == nullptr)
            {
                return EINVFN;
            }
            struct stat statbuf;
            int res = fstat(fd, &statbuf);
            if (res < 0)
            {
                DebugWarning2("() : fstat() -> %s", strerror(errno));
            }
            struct XATTR temp;
            statbuf2xattr(&temp, &statbuf);
            struct mutimbuf *mutim = (struct mutimbuf *) buf;
            mutim->acdate = temp.adate;
            mutim->actime = temp.atime;
            mutim->moddate = temp.mdate;
            mutim->modtime = temp.mtime;
            return E_OK;
        }

        case FTRUNCATE:
        {
            uint32_t newsize = be32toh(*((int32_t *) buf));
            int res = ftruncate(fd, newsize);
            if (res < 0)
            {
                DebugWarning2("() : ftruncate() -> %s", strerror(errno));
                return CConversion::host2AtariError(errno);
            }
            return E_OK;
        }

        // macOS specific commands are not supported
        case FMACOPENRES:
        case FMACGETTYCR:
        case FMACSETTYCR:
        case FMACMAGICEX:
            break;

        default:
            DebugWarning2("() : unsupported command 0x%04x", cmd);
            return EINVFN;
    }

    return EINVFN;
}


/** **********************************************************************************************
 *
 * @brief Read character from open file
 *
 * @param[in]  f     file descriptor
 * @param[in]  mode  bit 0: cooked, bit 1: echo
 *
 * @return character read or negative error code
 * @retval 0xff1a  end-of-file
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_getc(HOSTXFS_FD *f, uint16_t mode)
{
    DebugInfo2("(fd = 0x%0x, mode = %d)", f, mode);
    (void) mode;    // no cooking, no echo
    unsigned char c;
    INT32 ret;

    ret = dev_read(f, 1L, (char *) &c);
    if (ret < 0L)
    {
        // an error occurred
        return ret;
    }

    if (!ret)
    {
        // nothing read, return EOF
        return(0x0000ff1a);
    }

    // return the character read
    return c & 0x000000ff;
}


/** **********************************************************************************************
 *
 * @brief Read a line until LF from an open file
 *
 * @param[in]  f     file descriptor
 * @param[in]  buf   read buffer
 * @param[in]  size  size of read buffer
 * @param[in]  mode  bit 0: cooked, bit 1: echo
 *
 * @return number or characters read or negative error code
 *
 * @note LF is not stored to the buffer, and CR is ignored. The buffer is not zero terminated.
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_getline(HOSTXFS_FD *f, char *buf, INT32 size, uint16_t mode)
{
    DebugInfo2("(fd = 0x%0x, size = %d)", f, size);
    (void) mode;    // no cooking, no echo
    char c;
    INT32 processed, ret;

    for (processed = 0; processed < size;)
    {
        ret = dev_read(f, 1L, (char *) &c);
        if (ret < 0L)
        {
            // error
            return ret;
        }
        if (ret == 0L)
        {
            // end-of-file, stop here
            break;            // EOF
        }
        if (c == 0x0d)
        {
            // ignore CR
            continue;
        }
        if (c == 0x0a)
        {
            // LF, stop here
            break;
        }

        processed++;
        *buf++ = c;
    }

    return processed;
}


/** **********************************************************************************************
 *
 * @brief Write character to an open file
 *
 * @param[in]  f     file descriptor
 * @param[in]  mode  bit 0: cooked, bit 1: echo
 * @param[in]  val   character to write, only eight bits used
 *
 * @return 1 or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::dev_putc(HOSTXFS_FD *f, uint16_t mode, INT32 val)
{
    DebugInfo2("(fd = 0x%0x, mode = %d)", f, mode);
    (void) mode;    // no cooking, no echo
    char c;

    c = (char) val;
    return dev_write(f, 1L, (char *) & c);
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: Dispatcher for file system driver (experimental variant for newer kernel API)
 *
 * @param[in] param             68k address of parameter structure
 * @param[in] addrOffset68k     Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 * @note There is no endian conversion of the return value, because this is already
 *       done inside the 68k emulator.
 *
 ************************************************************************************************/
INT32 CHostXFS::XFSFunctions_NG(UINT32 param, uint8_t *addrOffset68k)
{
    UINT16 fncode;
    INT32 doserr;
    unsigned char *params = addrOffset68k + param;

    DebugInfo2("(param = %u)", param);

    fncode = getAtariBE16(params);
    params += 2;
    switch(fncode)
    {
        case 0:
        {
            struct syncparm
            {
                PTR32_BE dmd;
            } __attribute__((packed));
            syncparm *psyncparm = (syncparm *) params;
            GET_PTR_NZ_68K(dmd68k, psyncparm->dmd)
            XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
            doserr = xfs_sync_NG(dmd);
            break;
        }

        case 1:
        {
            struct ptermparm
            {
                PTR32_BE pd;        // PD *
            } __attribute__((packed));
            ptermparm *pptermparm = (ptermparm *) params;
            GET_PTR_68K(pd68k, pptermparm->pd)
            xfs_pterm(be32toh(pptermparm->pd), addrOffset68k);
            doserr = E_OK;
            break;
        }

        case 2:
        {
            struct drv_openparm
            {
                PTR32_BE dmd;       // DMD *
            } __attribute__((packed));
            drv_openparm *pdrv_openparm = (drv_openparm *) params;
            GET_PTR_NZ_68K(dmd68k, pdrv_openparm->dmd)
            XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
            doserr = xfs_drv_open_NG(dmd, addrOffset68k);
            break;
        }

        case 3:
        {
            struct drv_closeparm
            {
                PTR32_BE dmd;       // DMD *
                UINT16_BE mode;
            } __attribute__((packed));
            drv_closeparm *pdrv_closeparm = (drv_closeparm *) params;
            GET_PTR_NZ_68K(dmd68k, pdrv_closeparm->dmd)
            XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
            doserr = xfs_drv_close_NG(dmd, be16toh(pdrv_closeparm->mode));
            break;
        }

        case 4:
        {
            struct path2DDparm
            {
                PTR32_BE dd;            // HOSTXFS_DD *
                PTR32_BE rel_dd;        // HOSTXFS_DD *
                PTR32_BE pathname;      // [in,out] char *
                UINT16_BE mode;
                UINT16_BE dir_drive;    // [out]
                PTR32_BE symlink_target;       // [out] char *
            } __attribute__((packed));

            //
            // input parameters
            //

            path2DDparm *ppath2DDparm = (path2DDparm *) params;
            GET_PTR_NZ_68K(dd68k, ppath2DDparm->dd)
            GET_PTR_NZ_68K(rel_dd68k, ppath2DDparm->rel_dd)
            GET_PTR_NZ_68K(pathname68k, ppath2DDparm->pathname)
            GET_PTR_68K(symlink68k, ppath2DDparm->symlink_target)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            HOSTXFS_DD *rel_dd = (HOSTXFS_DD *) (addrOffset68k + rel_dd68k);
            const char *pathname = (const char *) (addrOffset68k + pathname68k);
            char *symlink_target = (symlink68k == 0) ? nullptr : ((char *) (addrOffset68k + symlink68k));
            uint16_t dir_drive = be16toh(ppath2DDparm->dir_drive);  // should be 0xffff

            doserr = xfs_path2DD_NG(
                    dd, rel_dd, &pathname,
                    be16toh(ppath2DDparm->mode),  &dir_drive,
                    &symlink_target, addrOffset68k);

            //
            // output parameters
            //

            ppath2DDparm->pathname = htobe32((uint32_t) ((uint8_t *) pathname - addrOffset68k));
            ppath2DDparm->dir_drive = htobe16(dir_drive);
            ppath2DDparm->symlink_target = (symlink_target == nullptr) ? 0 : htobe32((uint32_t) ((uint8_t *) symlink_target - addrOffset68k));
            break;
        }

        case 5:
        {
            struct sfirstparm
            {
                PTR32_BE dd;            // HOSTXFS_DD *
                PTR32_BE name;          // char *
                PTR32_BE dta;           // MAC_DTA *
                UINT16_BE attrib;
                PTR32_BE symlink_target;       // [out] char *
            } __attribute__((packed));
            sfirstparm *psfirstparm = (sfirstparm *) params;
            GET_PTR_NZ_68K(dd68k, psfirstparm->dd)
            GET_PTR_NZ_68K(name68k, psfirstparm->name)
            GET_PTR_NZ_68K(dta68k, psfirstparm->dta)
            GET_PTR_68K(symlink68k, psfirstparm->symlink_target)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const char *name = (const char *) (addrOffset68k + name68k);
            MX_DTA *dta = (MX_DTA *) (addrOffset68k + dta68k);
            uint16_t attrib = be16toh(psfirstparm->attrib);
            char *symlink_target = (symlink68k == 0) ? nullptr : ((char *) (addrOffset68k + symlink68k));

            doserr = xfs_sfirst_NG(dd, name, dta, attrib, &symlink_target, addrOffset68k);

            //
            // output parameters
            //

            psfirstparm->symlink_target = (symlink_target == nullptr) ? 0 : htobe32((uint32_t) ((uint8_t *) symlink_target - addrOffset68k));
            break;
        }

        case 6:
        {
            struct snextparm
            {
                PTR32_BE dta;           // MAC_DTA *
                PTR32_BE dmd;           // DMD *
                PTR32_BE symlink_target;       // [out] char *
            } __attribute__((packed));
            snextparm *psnextparm = (snextparm *) params;
            GET_PTR_NZ_68K(dmd68k, psnextparm->dmd)
            GET_PTR_NZ_68K(dta68k, psnextparm->dta)
            GET_PTR_68K(symlink68k, psnextparm->symlink_target)

            XFS_DMD *dmd = (XFS_DMD *) (addrOffset68k + dmd68k);
            MX_DTA *dta = (MX_DTA *) (addrOffset68k + dta68k);
            char *symlink_target = (symlink68k == 0) ? nullptr : ((char *) (addrOffset68k + symlink68k));

            doserr = xfs_snext_NG(dmd, dta, &symlink_target);

            //
            // output parameters
            //

            psnextparm->symlink_target = (symlink_target == nullptr) ? 0 : htobe32((uint32_t) ((uint8_t *) symlink_target - addrOffset68k));
            break;
        }

        case 7:
        {
            struct fopenparm
            {
                PTR32_BE fd;            // HOSTXFS_FD *
                PTR32_BE name;          // char *
                PTR32_BE dd;            // HOSTXFS_DD *
                UINT16_BE omode;
                UINT16_BE attrib;
                PTR32_BE symlink_target;       // [out] char *
            } __attribute__((packed));
            fopenparm *pfopenparm = (fopenparm *) params;
            GET_PTR_NZ_68K(fd68k, pfopenparm->fd)
            GET_PTR_NZ_68K(dd68k, pfopenparm->dd)
            GET_PTR_NZ_68K(name68k, pfopenparm->name)
            GET_PTR_68K(symlink68k, pfopenparm->symlink_target)

            HOSTXFS_FD *fd = (HOSTXFS_FD *) (addrOffset68k + fd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            uint16_t omode = be16toh(pfopenparm->omode);
            uint16_t attrib = be16toh(pfopenparm->attrib);
            char *symlink_target = (symlink68k == 0) ? nullptr : ((char *) (addrOffset68k + symlink68k));

            doserr = xfs_fopen_NG(fd, name, dd, omode, attrib, &symlink_target, addrOffset68k);

            //
            // output parameters
            //

            pfopenparm->symlink_target = (symlink_target == nullptr) ? 0 : htobe32((uint32_t) ((uint8_t *) symlink_target - addrOffset68k));
            break;
        }

        case 8:
        {
            struct fdeleteparm
            {
                PTR32_BE dd;            // HOSTXFS_DD *
                PTR32_BE name;          // char *
            } __attribute__((packed));
            fdeleteparm *pfdeleteparm = (fdeleteparm *) params;
            GET_PTR_NZ_68K(dd68k, pfdeleteparm->dd)
            GET_PTR_NZ_68K(name68k, pfdeleteparm->name)

            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);

            doserr = xfs_fdelete_NG(dd, name, addrOffset68k);
            break;
        }

        case 9:
        {
            struct flinkparm
            {
                PTR32_BE dd_from;       // HOSTXFS_DD *
                PTR32_BE dd_to;         // HOSTXFS_DD *
                PTR32_BE name_from;     // char *
                PTR32_BE name_to;       // char *
                UINT16_BE mode;
            } __attribute__((packed));
            flinkparm *pflinkparm = (flinkparm *) params;
            GET_PTR_NZ_68K(dd68k_from, pflinkparm->dd_from)
            GET_PTR_NZ_68K(dd68k_to, pflinkparm->dd_to)
            GET_PTR_NZ_68K(name68k_from, pflinkparm->name_from)
            GET_PTR_NZ_68K(name68k_to, pflinkparm->name_to)

            HOSTXFS_DD *dd_from = (HOSTXFS_DD *) (addrOffset68k + dd68k_from);
            HOSTXFS_DD *dd_to = (HOSTXFS_DD *) (addrOffset68k + dd68k_to);
            const unsigned char *name_from = (const unsigned char *) (addrOffset68k + name68k_from);
            const unsigned char *name_to = (const unsigned char *) (addrOffset68k + name68k_to);
            uint16_t mode = be16toh(pflinkparm->mode);

            doserr = xfs_link_NG(dd_from, dd_to, name_from, name_to, mode, addrOffset68k);
            break;
        }

        case 10:
        {
            struct xattrparm
            {
                PTR32_BE dd;            // HOSTXFS_DD *
                PTR32_BE name;          // char *
                PTR32_BE xattr;         // XATTR *
                UINT16_BE mode;
                PTR32_BE symlink_target;       // [out] char *
            } __attribute__((packed));
            xattrparm *pxattrparm = (xattrparm *) params;
            GET_PTR_NZ_68K(dd68k, pxattrparm->dd)
            GET_PTR_NZ_68K(name68k, pxattrparm->name)
            GET_PTR_NZ_68K(xattr68k, pxattrparm->xattr)
            GET_PTR_68K(symlink68k, pxattrparm->symlink_target)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            XATTR * xattr = (XATTR *) (addrOffset68k + xattr68k);
            uint16_t mode = be16toh(pxattrparm->mode);
            char *symlink_target = (symlink68k == 0) ? nullptr : ((char *) (addrOffset68k + symlink68k));

            doserr = xfs_xattr_NG(dd, name, xattr, mode, &symlink_target, addrOffset68k);

            //
            // output parameters
            //

            // just in case the function changed the address of the symbolic link,
            // but maybe we should omit that...
            pxattrparm->symlink_target = (symlink_target == nullptr) ? 0 : htobe32((uint32_t) ((uint8_t *) symlink_target - addrOffset68k));
            break;
        }

        case 11:
        {
            struct attribparm
            {
                PTR32_BE dd;            // HOSTXFS_DD *
                PTR32_BE name;          // char *
                UINT16_BE rwmode;
                UINT16_BE attr;
                PTR32_BE symlink_target;       // [out] char *
            } __attribute__((packed));
            attribparm *pattribparm = (attribparm *) params;
            GET_PTR_NZ_68K(dd68k, pattribparm->dd)
            GET_PTR_NZ_68K(name68k, pattribparm->name)
            GET_PTR_68K(symlink68k, pattribparm->symlink_target)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            uint16_t rwmode = be16toh(pattribparm->rwmode);
            uint16_t attr = be16toh(pattribparm->attr);
            char *symlink_target = (symlink68k == 0) ? nullptr : ((char *) (addrOffset68k + symlink68k));

            doserr = xfs_attrib_NG(dd, name, rwmode, attr, &symlink_target, addrOffset68k);

            //
            // output parameters
            //

            pattribparm->symlink_target = (symlink_target == nullptr) ? 0 : htobe32((uint32_t) ((uint8_t *) symlink_target - addrOffset68k));
            break;
        }

        case 12:
        {
            struct chownparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE name;      // char *
                UINT16_BE uid;
                UINT16_BE gid;
            } __attribute__((packed));
            chownparm *pchownparm = (chownparm *) params;
            GET_PTR_NZ_68K(dd68k, pchownparm->dd)
            GET_PTR_NZ_68K(name68k, pchownparm->name)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            uint16_t uid = be16toh(pchownparm->uid);
            uint16_t gid = be16toh(pchownparm->gid);

            doserr = xfs_fchown_NG(dd, name, uid, gid, addrOffset68k);
            break;
        }

        case 13:
        {
            struct chmodparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE name;      // char *
                UINT16_BE fmode;
            } __attribute__((packed));
            chmodparm *pchmodparm = (chmodparm *) params;
            GET_PTR_NZ_68K(dd68k, pchmodparm->dd)
            GET_PTR_NZ_68K(name68k, pchmodparm->name)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            uint16_t fmode = be16toh(pchmodparm->fmode);

            doserr = xfs_fchmod_NG(dd, name, fmode, addrOffset68k);
            break;
        }

        case 14:
        {
            struct dcreateparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE name;      // char *
                UINT16_BE mode;
            } __attribute__((packed));
            dcreateparm *pdcreateparm = (dcreateparm *) params;
            GET_PTR_NZ_68K(dd68k, pdcreateparm->dd)
            GET_PTR_NZ_68K(name68k, pdcreateparm->name)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            uint16_t mode = be16toh(pdcreateparm->mode);

            doserr = xfs_dcreate_NG(dd, name, mode, addrOffset68k);
            break;
        }

        case 15:
        {
            struct ddeleteparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
            } __attribute__((packed));
            ddeleteparm *pddeleteparm = (ddeleteparm *) params;
            GET_PTR_NZ_68K(dd68k, pddeleteparm->dd)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);

            doserr = xfs_ddelete_NG(dd, addrOffset68k);
            break;
        }

        case 16:
        {
            struct dd2nameparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE buf;        // char *
                UINT16_BE bufsiz;
            } __attribute__((packed));
            dd2nameparm *pdd2nameparm = (dd2nameparm *) params;
            GET_PTR_NZ_68K(dd68k, pdd2nameparm->dd)
            GET_PTR_NZ_68K(buf68k, pdd2nameparm->buf)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            char *buf = (char *) (addrOffset68k + buf68k);
            uint16_t bufsiz = be16toh(pdd2nameparm->bufsiz);

            doserr = xfs_DD2name_NG(dd, buf, bufsiz, addrOffset68k);
            break;
        }

        case 17:
        {
            struct dopendirparm
            {
                PTR32_BE dirh;        // HOSTXFS_DHD *
                PTR32_BE dd;        // HOSTXFS_DD *
                UINT16_BE tosflag;
            } __attribute__((packed));
            dopendirparm *pdopendirparm = (dopendirparm *) params;
            GET_PTR_NZ_68K(dirh68k, pdopendirparm->dirh)
            GET_PTR_NZ_68K(dd68k, pdopendirparm->dd)

            HOSTXFS_DHD *dirh = (HOSTXFS_DHD *) (addrOffset68k + dirh68k);
            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            uint16_t tosflag = be16toh(pdopendirparm->tosflag);

            doserr = xfs_dopendir_NG(dirh, dd, tosflag, addrOffset68k);
            break;
        }

        case 18:
        {
            struct dreaddirparm
            {
                PTR32_BE dirh;        // HOSTXFS_DHD *
                UINT16_BE bufsiz;
                PTR32_BE buf;        // char *
                PTR32_BE xattr;     // XATTR * or NULL
                PTR32_BE xr;        // INT32 * or NULL
            } __attribute__((packed));
            dreaddirparm *pdreaddirparm = (dreaddirparm *) params;
            GET_PTR_NZ_68K(dirh68k, pdreaddirparm->dirh)
            GET_PTR_NZ_68K(buf68k, pdreaddirparm->buf)
            GET_PTR_68K(xattr68k, pdreaddirparm->xattr)
            GET_PTR_68K(xr68k, pdreaddirparm->xr)

            HOSTXFS_DHD *dirh = (HOSTXFS_DHD *) (addrOffset68k + dirh68k);
            unsigned char *buf = (unsigned char *) (addrOffset68k + buf68k);
            XATTR *xattr = (xattr68k) ? ((XATTR *) (addrOffset68k + xattr68k)) : nullptr;
            INT32_BE *xr = (xr68k) ?  ((INT32_BE *) (addrOffset68k + xr68k)) : nullptr;
            uint16_t bufsiz = be16toh(pdreaddirparm->bufsiz);

            doserr = xfs_dreaddir_NG(dirh, bufsiz, buf, xattr, xr, addrOffset68k);
            break;
        }

        case 19:
        {
            struct drewinddirparm
            {
                PTR32_BE dirh;        // HOSTXFS_DHD *
            } __attribute__((packed));
            drewinddirparm *pdrewinddirparm = (drewinddirparm *) params;
            GET_PTR_NZ_68K(dirh68k, pdrewinddirparm->dirh)

            HOSTXFS_DHD *dirh = (HOSTXFS_DHD *) (addrOffset68k + dirh68k);

            doserr = xfs_drewinddir_NG(dirh, addrOffset68k);
            break;
        }

        case 20:
        {
            struct dclosedirparm
            {
                PTR32_BE dirh;        // HOSTXFS_DHD *
            } __attribute__((packed));
            dclosedirparm *pdclosedirparm = (dclosedirparm *) params;
            GET_PTR_NZ_68K(dirh68k, pdclosedirparm->dirh)

            HOSTXFS_DHD *dirh = (HOSTXFS_DHD *) (addrOffset68k + dirh68k);

            doserr = xfs_dclosedir_NG(dirh, addrOffset68k);
            break;
        }

        case 21:
        {
            struct dpathconfparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                UINT16_BE which;
            } __attribute__((packed));
            dpathconfparm *pdpathconfparm = (dpathconfparm *) params;
            GET_PTR_NZ_68K(dd68k, pdpathconfparm->dd)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            uint16_t which = be16toh(pdpathconfparm->which);

            doserr = xfs_dpathconf_NG(dd, which, addrOffset68k);
            break;
        }

        case 22:
        {
            struct dfreeparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE data;    // UINT32 data[4]
            } __attribute__((packed));
            dfreeparm *pdfreeparm = (dfreeparm *) params;
            GET_PTR_NZ_68K(dd68k, pdfreeparm->dd)
            GET_PTR_NZ_68K(data68k, pdfreeparm->data)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            UINT32_BE *data = (UINT32_BE *) (addrOffset68k + data68k);

            doserr = xfs_dfree_NG(dd, data, addrOffset68k);
#ifdef DEBUG_VERBOSE
            __dump((const unsigned char *) (AdrOffset68k + CFSwapInt32BigToHost(pdfreeparm->data)), 16);
#endif
            break;
        }

        case 23:
        {
            struct wlabelparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE name;      // char *
            } __attribute__((packed));
            wlabelparm *pwlabelparm = (wlabelparm *) params;
            GET_PTR_NZ_68K(dd68k, pwlabelparm->dd)
            GET_PTR_NZ_68K(name68k, pwlabelparm->name)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);

            doserr = xfs_wlabel_NG(dd, name, addrOffset68k);
            break;
        }

        case 24:
        {
            struct rlabelparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE buf;       // char *
                UINT16_BE bufsiz;
            } __attribute__((packed));
            rlabelparm *prlabelparm = (rlabelparm *) params;
            GET_PTR_NZ_68K(dd68k, prlabelparm->dd)
            GET_PTR_NZ_68K(buf68k, prlabelparm->buf)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            unsigned char *buf = (unsigned char *) (addrOffset68k + buf68k);
            uint16_t bufsiz = be16toh(prlabelparm->bufsiz);

            doserr = xfs_rlabel_NG(dd, buf, bufsiz, addrOffset68k);
            break;
        }

        case 25:
        {
            struct symlinkparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE name;      // char *
                PTR32_BE to;        // char *
            } __attribute__((packed));
            symlinkparm *psymlinkparm = (symlinkparm *) params;
            GET_PTR_NZ_68K(dd68k, psymlinkparm->dd)
            GET_PTR_NZ_68K(name68k, psymlinkparm->name)
            GET_PTR_NZ_68K(to68k, psymlinkparm->to)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            const unsigned char *to = (const unsigned char *) (addrOffset68k + to68k);

            doserr = xfs_symlink_NG(dd, name, to, addrOffset68k);
            break;
        }

        case 26:
        {
            struct readlinkparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE name;      // char *
                PTR32_BE buf;        // char *
                UINT16_BE bufsiz;
            } __attribute__((packed));
            readlinkparm *preadlinkparm = (readlinkparm *) params;
            GET_PTR_NZ_68K(dd68k, preadlinkparm->dd)
            GET_PTR_NZ_68K(name68k, preadlinkparm->name)
            GET_PTR_NZ_68K(buf68k, preadlinkparm->buf)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            unsigned char *buf = (unsigned char *) (addrOffset68k + buf68k);
            uint16_t bufsiz = be16toh(preadlinkparm->bufsiz);

            doserr = xfs_readlink_NG(dd, name, buf, bufsiz, addrOffset68k);
            break;
        }

        case 27:
        {
            struct dcntlparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
                PTR32_BE name;      // char *
                UINT16_BE cmd;
                INT32_BE arg;       // void * or NULL
            } __attribute__((packed));
            dcntlparm *pdcntlparm = (dcntlparm *) params;
            GET_PTR_NZ_68K(dd68k, pdcntlparm->dd)
            GET_PTR_NZ_68K(name68k, pdcntlparm->name)
            GET_PTR_NZ_68K(arg68k, pdcntlparm->arg)

            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + dd68k);
            const unsigned char *name = (const unsigned char *) (addrOffset68k + name68k);
            void *arg = (arg68k) ? ((void *) (addrOffset68k + arg68k)) : nullptr;
            uint16_t cmd = be16toh(pdcntlparm->cmd);

            doserr = xfs_dcntl_NG(dd, name, cmd, arg, addrOffset68k);
            break;
        }

        case 28:
        {
            struct freeddparm
            {
                PTR32_BE dd;        // HOSTXFS_DD *
            } __attribute__((packed));
            freeddparm *pfreeddparm = (freeddparm *) params;
            GET_PTR_NZ_68K(dd68k, pfreeddparm->dd)
            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + be32toh(pfreeddparm->dd));

            doserr = xfs_freeDD(dd, addrOffset68k);
            break;
        }

        default:
            doserr = EINVFN;
            break;
    }

#ifdef DEBUG_VERBOSE
    DebugInfo("CHostXFS::XFSFunctions => %d (= 0x%08x)", (int) doserr, (int) doserr);
#endif
    return doserr;
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: Dispatcher for file system driver
 *
 * @param[in] param             68k address of parameter structure
 * @param[in] addrOffset68k     Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 * @note There is no endian conversion of the return value, because this is already
 *       done inside the 68k emulator.
 *
 ************************************************************************************************/
INT32 CHostXFS::XFSFunctions(UINT32 param, uint8_t *addrOffset68k)
{
    UINT16 fncode;
    INT32 doserr;
    unsigned char *params = addrOffset68k + param;

    DebugInfo2("(param = %u)", param);

    fncode = getAtariBE16(params);
#ifdef DEBUG_VERBOSE
    DebugInfo("CHostXFS::XFSFunctions(%d)", (int) fncode);
    if (fncode == 7)
    {
/*
        if (!m68k_trace_trigger)
        {
            // ab dem ersten fopen() tracen
            m68k_trace_trigger = 1;
            _DumpAtariMem("AtariMemOnFirstXfsCall.data");
        }
*/
    }
#endif
    params += 2;
    switch(fncode)
    {
        case 0:
        {
            struct syncparm
            {
                UINT16 drv;
            } __attribute__((packed));
            syncparm *psyncparm = (syncparm *) params;
            doserr = xfs_sync(be16toh(psyncparm->drv));
            break;
        }

        case 1:
        {
            struct ptermparm
            {
                UINT32 pd;        // PD *
            } __attribute__((packed));
            ptermparm *pptermparm = (ptermparm *) params;
            xfs_pterm(be32toh(pptermparm->pd), addrOffset68k);
            doserr = E_OK;
            break;
        }

        case 2:
        {
            struct drv_openparm
            {
                UINT16 drv;
                UINT32 dd;        // MXFSDD *
                INT32 flg_ask_diskchange;    // in fact: DMD->D_XFS (68k-Pointer or NULL)
            } __attribute__((packed));
            drv_openparm *pdrv_openparm = (drv_openparm *) params;
            doserr = xfs_drv_open(
                    be16toh(pdrv_openparm->drv),
                    (MXFSDD *) (addrOffset68k + be32toh(pdrv_openparm->dd)),
                    be32toh(pdrv_openparm->flg_ask_diskchange));
            break;
        }

        case 3:
        {
            struct drv_closeparm
            {
                UINT16 drv;
                UINT16 mode;
            } __attribute__((packed));
            drv_closeparm *pdrv_closeparm = (drv_closeparm *) params;
            doserr = xfs_drv_close(be16toh(pdrv_closeparm->drv),
                                        be16toh(pdrv_closeparm->mode));
            break;
        }

        case 4:
        {
            struct path2DDparm
            {
                UINT16 mode;
                UINT16 drv;
                UINT32 rel_dd;    // MXFSDD *
                UINT32 pathname;        // char *
                UINT32 remain_path;        // char **
                UINT32 symlink_dd;    // MXFSDD *
                UINT32 symlink_target;        // char **
                UINT32 dd;        // MXFSDD *
                UINT32 dir_drive;
            } __attribute__((packed));
            const char *remain_path;
            const char *symlink_target;

            path2DDparm *ppath2DDparm = (path2DDparm *) params;
            uint32_t pathname = be32toh(ppath2DDparm->pathname);
            if (pathname >= mem68kSize)
            {
                DebugError2("() - Path2DD parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_path2DD(
                    be16toh(ppath2DDparm->mode),
                    be16toh(ppath2DDparm->drv),
                    (MXFSDD *) (addrOffset68k + be32toh(ppath2DDparm->rel_dd)),
                    (char *) (addrOffset68k + pathname),
                    &remain_path,
                    (MXFSDD *) (addrOffset68k + be32toh(ppath2DDparm->symlink_dd)),
                    &symlink_target,
                    (MXFSDD *) (addrOffset68k + be32toh(ppath2DDparm->dd)),
                    (UINT16 *) (addrOffset68k + be32toh(ppath2DDparm->dir_drive))
                    );

            // calculate Atari address from host address
            uint32_t emuAddr = remain_path - (char *) addrOffset68k;
            // store to result
            setAtariBE32(addrOffset68k + be32toh(ppath2DDparm->remain_path), emuAddr);
            emuAddr = symlink_target - (char *) addrOffset68k;
            setAtariBE32(addrOffset68k + be32toh(ppath2DDparm->symlink_target), emuAddr);
#ifdef DEBUG_VERBOSE
            __dump((const unsigned char *) ppath2DDparm, sizeof(*ppath2DDparm));
            if (doserr >= 0)
                DebugInfo(" restpath = „%s“", remain_path);
#endif
            break;
        }

        case 5:
        {
            struct sfirstparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
                UINT32 dta;        // MAC_DTA *
                UINT16 attrib;
            } __attribute__((packed));
            sfirstparm *psfirstparm = (sfirstparm *) params;
            uint32_t dd = be32toh(psfirstparm->dd);
            uint32_t name = be32toh(psfirstparm->name);
            uint32_t dta = be32toh(psfirstparm->dta);
            if ((dd >= mem68kSize) || (name >= mem68kSize) || (dta >= mem68kSize))
            {
                DebugError2("() - Fsfirst parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_sfirst(
                    be16toh(psfirstparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (char *) (addrOffset68k + name),
                    (MX_DTA *) (addrOffset68k + dta),
                    be16toh(psfirstparm->attrib)
                    );
            break;
        }

        case 6:
        {
            struct snextparm
            {
                UINT16 drv;
                UINT32 dta;        // MAC_DTA *
            } __attribute__((packed));
            snextparm *psnextparm = (snextparm *) params;
            uint32_t dta = be32toh(psnextparm->dta);
            if (dta >= mem68kSize)
            {
                DebugError2("() - Fsnext dta pointer 0x%08x is invalid", dta);
                return TOS_EINVAL;
            }

            doserr = xfs_snext(
                    be16toh(psnextparm->drv),
                    (MX_DTA *) (addrOffset68k + dta)
                    );
            break;
        }

        case 7:
        {
            struct fopenparm
            {
                UINT32 name;    // char *
                UINT16 drv;
                UINT32 dd;        //MXFSDD *
                UINT16 omode;
                UINT16 attrib;
            } __attribute__((packed));
            fopenparm *pfopenparm = (fopenparm *) params;
            uint32_t name = be32toh(pfopenparm->name);
            uint32_t dd = be32toh(pfopenparm->dd);
            if (name >= mem68kSize)
            {
                DebugError2("() - Fopen name pointer 0x%08x is invalid", name);
                return TOS_EINVAL;
            }
            if (dd >= mem68kSize)
            {
                DebugError2("() - Fopen dd pointer 0x%08x is invalid", dd);
                return TOS_EINVAL;
            }

            doserr = xfs_fopen(
                    (unsigned char *) (addrOffset68k + name),
                    be16toh(pfopenparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    be16toh(pfopenparm->omode),
                    be16toh(pfopenparm->attrib)
                    );
            break;
        }

        case 8:
        {
            struct fdeleteparm
            {
                UINT16 drv;
                UINT32 dd;        //MXFSDD *
                UINT32 name;    // char *
            } __attribute__((packed));
            fdeleteparm *pfdeleteparm = (fdeleteparm *) params;
            uint32_t dd = be32toh(pfdeleteparm->dd);
            uint32_t name = be32toh(pfdeleteparm->name);
            if ((dd >= mem68kSize) || (name >= mem68kSize))
            {
                DebugError2("() - Fdelete parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_fdelete(
                    be16toh(pfdeleteparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name)
                    );
            break;
        }

        case 9:
        {
            struct flinkparm
            {
                UINT16 drv;
                UINT32 name1;    // char *
                UINT32 name2;    // char *
                UINT32 dd1;        // MXFSDD *
                UINT32 dd2;        // MXFSDD *
                UINT16 mode;
                UINT16 dst_drv;
            } __attribute__((packed));
            flinkparm *pflinkparm = (flinkparm *) params;
            uint32_t name1 = be32toh(pflinkparm->name1);
            uint32_t name2 = be32toh(pflinkparm->name2);
            uint32_t dd1 = be32toh(pflinkparm->dd1);
            uint32_t dd2 = be32toh(pflinkparm->dd2);
            if ((name1 >= mem68kSize) || (name2 >= mem68kSize) || (dd1 >= mem68kSize) || (dd2 >= mem68kSize))
            {
                DebugError2("() - Flink parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_link(
                    be16toh(pflinkparm->drv),
                    (unsigned char *) (addrOffset68k + name1),
                    (unsigned char *) (addrOffset68k + name2),
                    (MXFSDD *) (addrOffset68k + dd1),
                    (MXFSDD *) (addrOffset68k + dd2),
                    be16toh(pflinkparm->mode),
                    be16toh(pflinkparm->dst_drv)
                    );
            break;
        }

        case 10:
        {
            struct xattrparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
                UINT32 xattr;    // XATTR *
                UINT16 mode;
            } __attribute__((packed));
            xattrparm *pxattrparm = (xattrparm *) params;
            uint32_t dd = be32toh(pxattrparm->dd);
            uint32_t name = be32toh(pxattrparm->name);
            uint32_t xattr = be32toh(pxattrparm->xattr);
            if ((dd >= mem68kSize) || (name >= mem68kSize) || (xattr >= mem68kSize))
            {
                DebugError2("() - Fxattr parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_xattr(
                    be16toh(pxattrparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name),
                    (XATTR *) (addrOffset68k + xattr),
                    be16toh(pxattrparm->mode)
                    );
            break;
        }

        case 11:
        {
            struct attribparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
                UINT16 rwflag;
                UINT16 attr;
            } __attribute__((packed));
            attribparm *pattribparm = (attribparm *) params;
            uint32_t dd = be32toh(pattribparm->dd);
            uint32_t name = be32toh(pattribparm->name);
            if ((dd >= mem68kSize) || (name >= mem68kSize))
            {
                DebugError2("() - Fattrib parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_attrib(
                    be16toh(pattribparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name),
                    be16toh(pattribparm->rwflag),
                    be16toh(pattribparm->attr)
                    );
            break;
        }

        case 12:
        {
            struct chownparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
                UINT16 uid;
                UINT16 gid;
            } __attribute__((packed));
            chownparm *pchownparm = (chownparm *) params;
            uint32_t dd = be32toh(pchownparm->dd);
            uint32_t name = be32toh(pchownparm->name);
            if ((dd >= mem68kSize) || (name >= mem68kSize))
            {
                DebugError2("() - Fchown parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_fchown(
                    be16toh(pchownparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name),
                    be16toh(pchownparm->uid),
                    be16toh(pchownparm->gid)
                    );
            break;
        }

        case 13:
        {
            struct chmodparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
                UINT16 fmode;
            } __attribute__((packed));
            chmodparm *pchmodparm = (chmodparm *) params;
            uint32_t dd = be32toh(pchmodparm->dd);
            uint32_t name = be32toh(pchmodparm->name);
            if ((dd >= mem68kSize) || (name >= mem68kSize))
            {
                DebugError2("() - Fchmod parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_fchmod(
                    be16toh(pchmodparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name),
                    be16toh(pchmodparm->fmode)
                    );
            break;
        }

        case 14:
        {
            struct dcreateparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
            } __attribute__((packed));
            dcreateparm *pdcreateparm = (dcreateparm *) params;
            uint32_t dd = be32toh(pdcreateparm->dd);
            uint32_t name = be32toh(pdcreateparm->name);
            if ((dd >= mem68kSize) || (name >= mem68kSize))
            {
                DebugError2("() - Dcreate parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_dcreate(
                    be16toh(pdcreateparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name)
                    );
            break;
        }

        case 15:
        {
            struct ddeleteparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
            } __attribute__((packed));
            ddeleteparm *pddeleteparm = (ddeleteparm *) params;
            uint32_t dd = be32toh(pddeleteparm->dd);
            if (dd >= mem68kSize)
            {
                DebugError2("() - Ddelete parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_ddelete(
                    be16toh(pddeleteparm->drv),
                    (MXFSDD *) (addrOffset68k + dd)
                    );
            break;
        }

        case 16:
        {
            struct dd2nameparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 buf;        // char *
                UINT16 bufsiz;
            } __attribute__((packed));
            dd2nameparm *pdd2nameparm = (dd2nameparm *) params;
            uint32_t dd = be32toh(pdd2nameparm->dd);
            uint32_t buf = be32toh(pdd2nameparm->buf);
            if ((dd >= mem68kSize) || (buf >= mem68kSize))
            {
                DebugError2("() - DD2Name parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_DD2name(
                    be16toh(pdd2nameparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (char *) (addrOffset68k + buf),
                    be16toh(pdd2nameparm->bufsiz)
                    );
            break;
        }

        case 17:
        {
            struct dopendirparm
            {
                UINT32 dirh;        // MAC_DIRHANDLE *
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT16 tosflag;
            } __attribute__((packed));
            dopendirparm *pdopendirparm = (dopendirparm *) params;
            uint32_t dirh = be32toh(pdopendirparm->dirh);
            uint32_t dd = be32toh(pdopendirparm->dd);
            if ((dirh >= mem68kSize) || (dd >= mem68kSize))
            {
                DebugError2("() - Dopendir parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_dopendir(
                    (HOST_DIRHANDLE *) (addrOffset68k + dirh),
                    be16toh(pdopendirparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    be16toh(pdopendirparm->tosflag)
                    );
            break;
        }

        case 18:
        {
            struct dreaddirparm
            {
                UINT32 dirh;        // MAC_DIRHANDLE *
                UINT16 drv;
                UINT16 size;
                UINT32 buf;        // char *
                UINT32 xattr;    // XATTR * oder NULL
                UINT32 xr;        // INT32 * oder NULL
            } __attribute__((packed));
            dreaddirparm *pdreaddirparm = (dreaddirparm *) params;
            uint32_t dirh = be32toh(pdreaddirparm->dirh);
            uint32_t buf = be32toh(pdreaddirparm->buf);
            uint32_t xattr = be32toh(pdreaddirparm->xattr);
            uint32_t xr = be32toh(pdreaddirparm->xr);
            if ((dirh >= mem68kSize) || (buf >= mem68kSize) || (xattr >= mem68kSize) || (xr >= mem68kSize))
            {
                DebugError2("() - D(x)readdir parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_dreaddir(
                    (HOST_DIRHANDLE *) (addrOffset68k + dirh),
                    be16toh(pdreaddirparm->drv),
                    be16toh(pdreaddirparm->size),
                    (unsigned char *) (addrOffset68k + buf),
                    (XATTR *) ((pdreaddirparm->xattr) ? (addrOffset68k + xattr) : NULL),
                    (INT32 *) ((pdreaddirparm->xr) ? (addrOffset68k + xr) : NULL)
                    );
            break;
        }

        case 19:
        {
            struct drewinddirparm
            {
                UINT32 dirh;        // MAC_DIRHANDLE *
                UINT16 drv;
            } __attribute__((packed));
            drewinddirparm *pdrewinddirparm = (drewinddirparm *) params;
            uint32_t dirh = be32toh(pdrewinddirparm->dirh);
            if (dirh >= mem68kSize)
            {
                DebugError2("() - Drewinddir parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_drewinddir(
                    (HOST_DIRHANDLE *) (addrOffset68k + dirh),
                    be16toh(pdrewinddirparm->drv)
                    );
            break;
        }

        case 20:
        {
            struct dclosedirparm
            {
                UINT32 dirh;        // MAC_DIRHANDLE *
                UINT16 drv;
            } __attribute__((packed));
            dclosedirparm *pdclosedirparm = (dclosedirparm *) params;
            uint32_t dirh = be32toh(pdclosedirparm->dirh);
            if (dirh >= mem68kSize)
            {
                DebugError2("() - Drewinddir parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_dclosedir(
                    (HOST_DIRHANDLE *) (addrOffset68k + dirh),
                    be16toh(pdclosedirparm->drv)
                    );
            break;
        }

        case 21:
        {
            struct dpathconfparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT16 which;
            } __attribute__((packed));
            dpathconfparm *pdpathconfparm = (dpathconfparm *) params;
            uint32_t dd = be32toh(pdpathconfparm->dd);
            if (dd >= mem68kSize)
            {
                DebugError2("() - Dpathconf parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_dpathconf(
                    be16toh(pdpathconfparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    be16toh(pdpathconfparm->which)
                    );
            break;
        }

        case 22:
        {
            struct dfreeparm
            {
                UINT16 drv;
                INT32 dirID;
                UINT32 data;    // UINT32 data[4]
            } __attribute__((packed));
            dfreeparm *pdfreeparm = (dfreeparm *) params;
            uint32_t data = be32toh(pdfreeparm->data);
            if (data >= mem68kSize)
            {
                DebugError2("() - Dfree parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_dfree(
                    be16toh(pdfreeparm->drv),
                    pdfreeparm->dirID,
                    (UINT32 *) (addrOffset68k + data)
                    );
#ifdef DEBUG_VERBOSE
            __dump((const unsigned char *) (AdrOffset68k + CFSwapInt32BigToHost(pdfreeparm->data)), 16);
#endif
            break;
        }

        case 23:
        {
            struct wlabelparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
            } __attribute__((packed));
            wlabelparm *pwlabelparm = (wlabelparm *) params;
            uint32_t dd = be32toh(pwlabelparm->dd);
            uint32_t name = be32toh(pwlabelparm->name);
            if ((dd >= mem68kSize) || (name >= mem68kSize))
            {
                DebugError2("() - Wlabel parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_wlabel(
                    be16toh(pwlabelparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name)
                    );
            break;
        }

        case 24:
        {
            struct rlabelparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
                UINT16 bufsiz;
            } __attribute__((packed));
            rlabelparm *prlabelparm = (rlabelparm *) params;
            uint32_t dd = be32toh(prlabelparm->dd);
            uint32_t name = be32toh(prlabelparm->name);
            if ((dd >= mem68kSize) || (name >= mem68kSize))
            {
                DebugError2("() - Rlabel parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_rlabel(
                    be16toh(prlabelparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name),
                    be16toh(prlabelparm->bufsiz)
                    );
            break;
        }

        case 25:
        {
            struct symlinkparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
                UINT32 to;        // char *
            } __attribute__((packed));
            symlinkparm *psymlinkparm = (symlinkparm *) params;
            uint32_t dd = be32toh(psymlinkparm->dd);
            uint32_t name = be32toh(psymlinkparm->name);
            uint32_t to = be32toh(psymlinkparm->to);
            if ((dd >= mem68kSize) || (name >= mem68kSize) || (to >= mem68kSize))
            {
                DebugError2("() - Fsymlink parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_symlink(
                    be16toh(psymlinkparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name),
                    (unsigned char *) (addrOffset68k + to)
                    );
            break;
        }

        case 26:
        {
            struct readlinkparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
                UINT32 buf;        // char *
                UINT16 bufsiz;
            } __attribute__((packed));
            readlinkparm *preadlinkparm = (readlinkparm *) params;
            uint32_t dd = be32toh(preadlinkparm->dd);
            uint32_t name = be32toh(preadlinkparm->name);
            uint32_t buf = be32toh(preadlinkparm->buf);
            if ((dd >= mem68kSize) || (name >= mem68kSize) || (buf >= mem68kSize))
            {
                DebugError2("() - Freadlink parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_readlink(
                    be16toh(preadlinkparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name),
                    (unsigned char *) (addrOffset68k + buf),
                    be16toh(preadlinkparm->bufsiz)
                    );
            break;
        }

        case 27:
        {
            struct dcntlparm
            {
                UINT16 drv;
                UINT32 dd;    // MXFSDD *
                UINT32 name;    // char *
                UINT16 cmd;
                INT32 arg;
            } __attribute__((packed));
            dcntlparm *pdcntlparm = (dcntlparm *) params;
            uint32_t dd = be32toh(pdcntlparm->dd);
            uint32_t name = be32toh(pdcntlparm->name);
            uint32_t arg = be32toh(pdcntlparm->arg);
            if ((dd >= mem68kSize) || (name >= mem68kSize) || (arg >= mem68kSize))
            {
                DebugError2("() - Dcntl parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = xfs_dcntl(
                    be16toh(pdcntlparm->drv),
                    (MXFSDD *) (addrOffset68k + dd),
                    (unsigned char *) (addrOffset68k + name),
                    be16toh(pdcntlparm->cmd),
                    addrOffset68k + arg,
                    addrOffset68k
                    );
            break;
        }

        case 28:
        {
            struct freeddparm
            {
                UINT32 dd;    // HOSTXFS_DD *
            } __attribute__((packed));
            freeddparm *pfreeddparm = (freeddparm *) params;
            GET_PTR_NZ_68K(dd68k, pfreeddparm->dd)
            HOSTXFS_DD *dd = (HOSTXFS_DD *) (addrOffset68k + be32toh(pfreeddparm->dd));

            doserr = xfs_freeDD(dd, addrOffset68k);
            break;
        }

        default:
            doserr = EINVFN;
            break;
    }

#ifdef DEBUG_VERBOSE
    DebugInfo("CHostXFS::XFSFunctions => %d (= 0x%08x)", (int) doserr, (int) doserr);
#endif
    return doserr;
}


/** **********************************************************************************************
 *
 * @brief Emulator callback: Dispatcher for file driver
 *
 * @param[in] param             68k address of parameter structure
 * @param[in] addrOffset68k     Host address of 68k memory
 *
 * @return E_OK or negative error code
 *
 ************************************************************************************************/
INT32 CHostXFS::XFSDevFunctions(UINT32 param, uint8_t *addrOffset68k)
{
    INT32 doserr;
    unsigned char *params = addrOffset68k + param;
    UINT32 ifd;


    DebugInfo2("(param = %u)", param);

    // first 2 bytes: function code
    uint16_t fncode = getAtariBE16(params + 0);
    params += 2;    // proceed to next parameter
    // next 4 bytes: pointer to MAC_FD
    ifd = *((UINT32 *) params);
    params += 4;
    HOSTXFS_FD *f = (HOSTXFS_FD *) (addrOffset68k + be32toh(ifd));

#ifdef DEBUG_VERBOSE
    DebugInfo("CHostXFS::XFSDevFunctions(%d)", (int) fncode);
    __dump((const unsigned char *) f, sizeof(*f));
#endif
    switch(fncode)
    {
        case 0:
        {
            doserr = dev_close(f);
            break;
        }

        case 1:
        {
            struct devreadparm
            {
//                UINT32 f;    // MAC_FD *
                INT32 count;
                UINT32 buf;        // char *
            } __attribute__((packed));
            devreadparm *pdevreadparm = (devreadparm *) params;
            uint32_t buf = be32toh(pdevreadparm->buf);
            if (buf >= mem68kSize)
            {
                DebugError2("() - dev_read parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = dev_read(
                    f,
                    be32toh(pdevreadparm->count),
                    (char *) (addrOffset68k + buf)
                    );
            break;
        }

        case 2:
        {
            struct devwriteparm
            {
//                UINT32 f;    // MAC_FD *
                INT32 count;
                UINT32 buf;        // char *
            } __attribute__((packed));
            devwriteparm *pdevwriteparm = (devwriteparm *) params;
            uint32_t buf = be32toh(pdevwriteparm->buf);
            if (buf >= mem68kSize)
            {
                DebugError2("() - dev_write parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = dev_write(
                    f,
                    be32toh(pdevwriteparm->count),
                    (char *) (addrOffset68k + buf)
                    );
            break;
        }

        case 3:
        {
            struct devstatparm
            {
//                UINT32 f;    // MAC_FD *
                UINT32 unsel;    //void *
                UINT16 rwflag;
                INT32 apcode;
            } __attribute__((packed));
            devstatparm *pdevstatparm = (devstatparm *) params;
            doserr = dev_stat(
                    f,
                    (void *) (addrOffset68k + pdevstatparm->unsel),
                    be16toh(pdevstatparm->rwflag),
                    be32toh(pdevstatparm->apcode)
                    );
            break;
        }

        case 4:
        {
            struct devseekparm
            {
//                UINT32 f;    // MAC_FD *
                INT32 pos;
                UINT16 mode;
            } __attribute__((packed));
            devseekparm *pdevseekparm = (devseekparm *) params;
            doserr = dev_seek(
                    f,
                    be32toh(pdevseekparm->pos),
                    be16toh(pdevseekparm->mode)
                    );
            break;
        }

        case 5:
        {
            struct devdatimeparm
            {
//                UINT32 f;    // MAC_FD *
                UINT32 d;        // UINT16[2]
                UINT16 rwflag;
            } __attribute__((packed));
            devdatimeparm *pdevdatimeparm = (devdatimeparm *) params;
            uint32_t d = be32toh(pdevdatimeparm->d);
            if (d >= mem68kSize)
            {
                DebugError2("() - dev_datime parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = dev_datime(
                    f,
                    (UINT16 *) (addrOffset68k + d),
                    be16toh(pdevdatimeparm->rwflag)
                    );
            break;
        }

        case 6:
        {
            struct devioctlparm
            {
//                UINT32 f;    // MAC_FD *
                UINT16 cmd;
                UINT32 buf;        // void *
            } __attribute__((packed));
            devioctlparm *pdevioctlparm = (devioctlparm *) params;
            uint32_t buf = be32toh(pdevioctlparm->buf);
            if (buf >= mem68kSize)
            {
                DebugError2("() - dev_ioctl parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = dev_ioctl(
                    f,
                    be16toh(pdevioctlparm->cmd),
                    (void *) (addrOffset68k + buf)
                    );
            break;
        }

        case 7:
        {
            struct devgetcparm
            {
//                UINT32 f;    // MAC_FD *
                UINT16 mode;
            } __attribute__((packed));
            devgetcparm *pdevgetcparm = (devgetcparm *) params;
            doserr = dev_getc(
                    f,
                    be16toh(pdevgetcparm->mode)
                    );
            break;
        }

        case 8:
        {
            struct devgetlineparm
            {
//                UINT32 f;    // MAC_FD *
                UINT32 buf;        // char *
                INT32 size;
                UINT16 mode;
            } __attribute__((packed));
            devgetlineparm *pdevgetlineparm = (devgetlineparm *) params;
            uint32_t buf = be32toh(pdevgetlineparm->buf);
            if (buf >= mem68kSize)
            {
                DebugError2("() - dev_getline parameter pointer(s) outside memory range");
                return TOS_EINVAL;
            }

            doserr = dev_getline(
                    f,
                    (char *) (addrOffset68k + buf),
                    be32toh(pdevgetlineparm->size),
                    be16toh(pdevgetlineparm->mode)
                    );
            break;
        }

        case 9:
        {
            struct devputcparm
            {
//                UINT32 f;    // MAC_FD *
                UINT16 mode;
                INT32 val;
            } __attribute__((packed));
            devputcparm *pdevputcparm = (devputcparm *) params;
            doserr = dev_putc(
                    f,
                    be16toh(pdevputcparm->mode),
                    be32toh(pdevputcparm->val)
                    );
            break;
        }

        default:
            doserr = EINVFN;
            break;
    }
#ifdef DEBUG_VERBOSE
    DebugInfo("CHostXFS::XFSDevFunctions => %d", (int) doserr);
#endif
    return doserr;
}


/** **********************************************************************************************
 *
 * @brief Collect XFS drives
 *
 ************************************************************************************************/
void CHostXFS::activateXfsDrives()
{
    struct stat statbuf;

    xfs_drvbits = 0;
    for (int i = 0; i < NDRIVES; i++)
    {
        const char *path = Preferences::drvPath[i];
        unsigned flags = Preferences::drvFlags[i];
        if (path != nullptr)
        {
            int res = stat(path, &statbuf);
            if (res < 0)
            {
                (void) showAlert("Invalid Atari drive path:", path);
                continue;
            }
            // we should not get symbolic links here, because of stat, not lstat...
            mode_t ftype = (statbuf.st_mode & S_IFMT);
            if (ftype != S_IFDIR)
            {
                DebugInfo2("() -- Atari drive %c: is no directory: \"%s\"", 'A' + i, path);
                path = nullptr;
            }
        }

        if (path != nullptr)
        {
            drv_type[i] = eHostDir;
            drv_host_path[i] = CConversion::copyString(path);
            drv_longNames[i] = (flags & DRV_FLAG_8p3) == 0;
            drv_readOnly[i] = (flags & DRV_FLAG_RDONLY);
            drv_caseInsens[i] = (flags & DRV_FLAG_CASE_INSENS);
            xfs_drvbits |= (1 << i);
        }
        else
        {
            drv_host_path[i] = nullptr;    // invalid
            drv_longNames[i] = false;
            drv_readOnly[i] = false;
            drv_caseInsens[i] = false;      // case-sensitive, typical Linux/Unix file systems
        }

        drv_must_eject[i] = 0;
        drv_changed[i] = 0;
        drv_dirID[i] = 0;             // ?
    }

    // TODO: read from Preferences
    drv_atari_name['C' - 'A'] = "MAGIC";
    drv_atari_name['H' - 'A'] = "HOME";
    drv_atari_name['M' - 'A'] = "ROOT";
}


/** **********************************************************************************************
 *
 * @brief Remove a host directory drive so that it can be re-assigned
 *
 * @param[in] drv        Atari drive number 0..25
 *
 ************************************************************************************************/

void CHostXFS::eject(uint16_t drv)
{
    if ((drv < NDRIVES) && (drv_host_path[drv] != nullptr))
    {
        free((void *) drv_host_path[drv]);
        drv_host_path[drv] = nullptr;
        xfs_drvbits &= ~(1 << drv);
    }
}
