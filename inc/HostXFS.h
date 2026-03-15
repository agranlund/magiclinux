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
 * HostXFS.h
 * =========
 *
 * Structures for data exchange between host machine and hostXFS of MagiCLinux
 *
 */

#ifndef _MACXFS_H_INCLUDED_
#define _MACXFS_H_INCLUDED_

#include <stdint.h>
#include "Atari.h"
#include "HostHandles.h"
#include "preferences.h"

//#define SPECIALDRIVE_AB
#ifndef ELINK
#define ELINK -300
#endif


class CHostXFS
{
   public:

    /// keep track which Atari "drives" we are responsible for
    enum HostXFSDrvType
    {
        eNoHostXFS,     //< drive is NOT a host directory
        //eHostRoot,      //< drive is the host root directory, used for M:
        eHostDir        //< drive is a host directory
    };

    #if defined(_DEBUG)
    const char *xfsDrvTypeToStr(HostXFSDrvType type)
    {
        switch(type)
        {
            case eNoHostXFS: return "NoHostXFS"; break;
            //case eHostRoot: return "HostRoot"; break;
            case eHostDir: return "HostDir"; break;
            default: return "UNKNOWN"; break;
        }
    }
    #endif

    CHostXFS();
    ~CHostXFS();

    int init();
    void exit();
    INT32 XFSFunctions(uint32_t params, uint8_t *addrOffset68k);
    INT32 XFSFunctions_NG(uint32_t params, uint8_t *addrOffset68k);     // new version, experimental
    INT32 XFSDevFunctions(uint32_t params, uint8_t *addrOffset68k);
    void activateXfsDrives();
    void setActPdAddr(uint32_t * addr) {m_pAtariActPd = addr;}
    bool isDrvValid(uint16_t drv) { return ((drv < NDRIVES) && (drv_host_path[drv] != nullptr)); }
    // range check has been done before. TODO: any actions necessary here?
    // drv_close() already has been called.
    void eject(uint16_t drv);
    bool isAtariPath(const char *path);
    int atariPath2HostPath(const unsigned char *src, unsigned default_drv, char *dst, unsigned bufsiz);
    int hostPath2AtariPath(const char *src, unsigned default_drv, char unsigned *dst, unsigned bufsiz);

    // called from main thread. TODO: add semaphore
    void setNewDrv(uint16_t drv, const char *allocated_path, bool longnames, bool readonly)
    {
        if (drv < NDRIVES)
        {
            drv_host_path[drv] = allocated_path;
            drv_longNames[drv] = longnames;
            drv_caseInsens[drv] = false;
            drv_readOnly[drv] = readonly;
        }
    }
    uint32_t getDrvBits() { return xfs_drvbits; }


   private:

    #if 0
    /// file driver function table, here unused
    struct MX_DEV
    {
        INT32   dev_close;
        INT32   dev_read;
        INT32   dev_write;
        INT32   dev_stat;
        INT32   dev_seek;
        INT32   dev_datime;
        INT32   dev_ioctl;
        INT32   dev_getc;
        INT32   dev_getline;
        INT32   dev_putc;
    } __attribute__((packed));
    #endif

    // Atari DTA Buffer (Disk Transfer Address) for Fsfirst/Fsnext
    struct MX_DTA
    {
        // The first 20 bytes are officially "reserved"
        char     sname[11];         // name to search for, first byte zero means "invalidated"
        uint8_t  sattr;             // search attribute
        uint32_t hash;              // magic value to check ownership (host-endian)
        int16_t  vRefNum;           // MacOS volume (host-endian)
        int16_t  index;             // Index inside that directory (host-endian)
        // This is the public part
        uint8_t  dta_drive;         // officially reserved, but in fact the drive A..Z
        uint8_t  dta_attribute;     // file attribute
        UINT16   dta_time;          // file modification time (big endian)
        UINT16   dta_date;          // file modification date (big endian)
        UINT32   dta_len;           // file length (big endian)
        char     dta_name[14];      // file name, maximum 8+3 plus "." plus NUL
    } __attribute__((packed));

#if 0
    /// non XFS specific part of a Directory Descriptor
    struct MX_DD
    {
        UINT32  dd_dmd;             // struct _mx_dmd *dd_dmd;
        UINT16  dd_refcnt;
    } __attribute__((packed));

    /// non XFS specific part of a Drive Media Descriptor
    struct MX_DMD
    {
        UINT32  d_xfs;              // struct _mx_xfs *d_xfs;
        UINT16  d_drive;
        UINT32  d_root;             // MX_DD *d_root;
        UINT16  biosdev;
        UINT32  driver;
        UINT32  devcode;
    } __attribute__((packed));

    /// non XFS specific part of a File Descriptor
    struct MX_FD
    {
        UINT32  fd_dmd;                // struct _mx_dmd *fd_dmd
        UINT16  fd_refcnt;
        UINT16  fd_mode;
        UINT32  fd_dev;                // MX_DEV *fd_dev
    } __attribute__((packed));

    /// File Descriptor for the Host XFS.
    /// Theoretically this could be expanded, because the Atari side of the XFS (MACXFS.S)
    /// usuall provides pointers to the host side, but unfortunately xfs_open() instead must
    /// return the refnum, which is stored as big-endian. This is a design flaw.
    struct MAC_FD
    {
         MX_FD     fd;              // common part, big endian
         UINT16_BE refnum;          // host part: handle (big-endian)
         uint16_t  mod_tdate_dirty; // host part: Fdatime() had been called (host native endian)
         uint16_t  mod_time;        // host part: time code for Fdatime() (DOS-Codes) (host native endian)
         uint16_t  mod_date;        // host part: date code for Fdatime() (DOS-Codes) (host native endian)
    } __attribute__((packed));
#endif

    /// non XFS specific part of a Directory Handle Descriptor
    struct MX_DHD
    {
        UINT32    dhd_dmd;            // struct _mx_dmd *dhd_dmd;
    } __attribute__((packed));

    // There would be enough space to store all information we need, i.e.
    // a host handle with 32 bits and 64-bit host pointer to DIR, but instead we
    // store a host handle.
    struct HOST_DIRHANDLE
    {
        MX_DHD   dhd;               // common part, big endian
        uint16_t hostDirHdl;        // host directory handle id (host native endian)
        uint16_t tosflag;           // TOS mode, i.e. 8+3 and without inode (host native endian)
        uint32_t hash;              // magic value to check ownership (host-endian)
    } __attribute__((packed));

    /// HostXFS specific part of the Directory Descriptor.
    /// Unfortunately this cannot easily be expanded, because the Atari side of the XFS (MACXFS.S)
    /// does not provide a DD pointer to xfs_drv_open() on the host side and instead only deals with
    /// the MacOS specific structure members. They are copied from the stack to the newly
    /// created internal memory block. Or in other words: The Atari side of the XFS relies on
    /// exactly this structure. This is a design flaw.
    struct MXFSDD
    {
        int32_t dirID;          // host endian format
        uint16_t vRefNum;       // host endian format
    } __attribute__((packed));

    //bool GetXFSRootDir (short drv, short *vRefNum, long *dirID);
    UINT32 DriveToDeviceCode (short drv);
    long EjectDevice (short opcode, long device);

    //
    // attributes
    //

    bool drv_changed[NDRIVES];
    bool drv_must_eject[NDRIVES];
    uint32_t xfs_drvbits;
    const char *drv_host_path[NDRIVES];       // nullptr, if not valid
    const char *drv_atari_name[NDRIVES];      // nullptr, if not valid
    const uint32_t new_file_perm = 0600;      // Unix permissions for new files: rw-rw---- (user and group have rw access)
    long drv_dirID[NDRIVES];
    bool drv_longNames[NDRIVES];              // initialised with zeros
    bool drv_readOnly[NDRIVES];
    bool drv_caseInsens[NDRIVES];           // case-insensitive file system, like Apple's HFS(+)
    HostXFSDrvType drv_type[NDRIVES];
    uint32_t *m_pAtariActPd;
    uint32_t getActPd() {return be32toh(*m_pAtariActPd);}

    // static functions

    static bool nameto_8_3(const char *fname,
                unsigned char *dosname,
                bool upperCase, bool toAtari);
    static INT32 hostFd2Path(int dir_fd, char *pathbuf, uint16_t bufsiz);
    static int getDrvNo(char c);

    static int atariFnameToHostFname(const unsigned char *src, bool upperCase, char *dst, unsigned bufsiz);
    int atariFnameToHostFnameCond8p3(uint16_t drv, const unsigned char *atari_fname, char *host_fname, unsigned bufsiz);
    static int hostFnameToAtariFname(const char *src, unsigned char *dst, unsigned bufsiz);
    static bool hostFnameToAtariFname8p3(const char *host_fname, unsigned char *dosname, bool upperCase);
    static bool filename8p3_match(const char *pattern, const char *fname, bool upperCase);
    static bool pathElemToDTA8p3(const unsigned char *path, unsigned char *name, bool upperCase);
    static uint16_t statbuf2attrib(const struct stat *pstat, uint16_t *p_ast_mode);
    static void statbuf2xattr(XATTR *xattr, const struct stat *statbuf);

    // XFS calls

    INT32 xfs_sync(uint16_t drv);
    INT32 xfs_sync_NG(XFS_DMD *dmd);
    void xfs_pterm(uint32_t pd, uint8_t *addrOffset68k);
    INT32 xfs_drv_open(uint16_t drv, MXFSDD *dd, int32_t flg_ask_diskchange);
    INT32 xfs_drv_open_NG(XFS_DMD *dmd, uint8_t *addrOffset68k);
    INT32 xfs_drv_close(uint16_t drv, uint16_t mode);
    INT32 xfs_drv_close_NG(XFS_DMD *dmd, uint16_t mode);
    INT32 xfs_path2DD
    (
        uint16_t mode, uint16_t drv,
        const MXFSDD *rel_dd, const char *pathname,
        const char **remain_path, MXFSDD *symlink_dd, const char **symlink_target,
        MXFSDD *dd,
        UINT16 *dir_drive);
    INT32 xfs_path2DD_NG
    (
        HOSTXFS_DD *dd, const HOSTXFS_DD *rel_dd, const char **ppathname,
        uint16_t mode, uint16_t *dir_drive, char **symlink_target,
        uint8_t *addrOffset68k
    );
    INT32 xfs_sfirst_NG(const HOSTXFS_DD *dd, const char *name, MX_DTA *dta, uint16_t attrib, char **symlink_target,
        uint8_t *addrOffset68k);
    INT32 xfs_sfirst(uint16_t drv, const MXFSDD *dd, const char *name, MX_DTA *dta, uint16_t attrib);
    INT32 xfs_snext_NG(XFS_DMD *dmd, MX_DTA *dta, char **symlink_target);
    INT32 xfs_snext(uint16_t drv, MX_DTA *dta);
    INT32 xfs_fopen_NG(HOSTXFS_FD *fd, const unsigned char *name, HOSTXFS_DD *dd,
                uint16_t omode, uint16_t attrib, char **symlink_target,
                uint8_t *addrOffset68k);
    INT32 xfs_fopen(const unsigned char *name, uint16_t drv, MXFSDD *dd,
                uint16_t omode, uint16_t attrib);
    INT32 xfs_fdelete_NG(HOSTXFS_DD *dd, const unsigned char *name, uint8_t *addrOffset68k);
    INT32 xfs_fdelete(uint16_t drv, MXFSDD *dd, const unsigned char *name);
    INT32 xfs_link_NG(HOSTXFS_DD *dd_from, HOSTXFS_DD *dd_to,
                      const unsigned char *name_from, const unsigned char *name_to,
                      uint16_t mode, uint8_t *addrOffset68k);
    INT32 xfs_link(uint16_t drv, const unsigned char *name_from, const unsigned char *name_to,
                   MXFSDD *dd_from, MXFSDD *dd_to, uint16_t mode, uint16_t dst_drv);
    INT32 xfs_xattr_NG(HOSTXFS_DD *dd, const unsigned char *name,
                    XATTR *xattr, uint16_t mode, char **symlink_target, uint8_t *addrOffset68k);
    INT32 xfs_xattr(uint16_t drv, MXFSDD *dd, const unsigned char *name,
                    XATTR *xattr, uint16_t mode);
    INT32 xfs_attrib_NG(HOSTXFS_DD *dd, const unsigned char *name, uint16_t rwflag, uint16_t attr, char **symlink_target, uint8_t *addrOffset68k);
    INT32 xfs_attrib(uint16_t drv, MXFSDD *dd, const unsigned char *name, uint16_t rwflag, uint16_t attr);
    INT32 xfs_fchown_NG(HOSTXFS_DD *dd, const unsigned char *name, uint16_t uid, uint16_t gid, uint8_t *addrOffset68k);
    INT32 xfs_fchown(uint16_t drv, MXFSDD *dd, const unsigned char *name, uint16_t uid, uint16_t gid);
    INT32 xfs_fchmod_NG(HOSTXFS_DD *dd, const unsigned char *name, uint16_t fmode, uint8_t *addrOffset68k);
    INT32 xfs_fchmod(uint16_t drv, MXFSDD *dd, const unsigned char *name, uint16_t fmode);
    INT32 xfs_dcreate_NG(HOSTXFS_DD *dd, const unsigned char *name, uint16_t mode, uint8_t *addrOffset68k);
    INT32 xfs_dcreate(uint16_t drv, MXFSDD *dd, const unsigned char *name);
    INT32 xfs_ddelete_NG(HOSTXFS_DD *dd, uint8_t *addrOffset68k);
    INT32 xfs_ddelete(uint16_t drv, MXFSDD *dd);
    INT32 xfs_freeDD(HOSTXFS_DD *dd, uint8_t *addrOffset68k);
    INT32 xfs_DD2hostPath_NG(HOSTXFS_DD *dd, char *buf, uint16_t bufsiz);
    INT32 xfs_DD2hostPath(MXFSDD *dd, char *buf, uint16_t bufsiz);
    INT32 xfs_DD2name_NG(HOSTXFS_DD *dd, char *buf, uint16_t bufsiz, uint8_t *addrOffset68k);
    INT32 xfs_DD2name(uint16_t drv, MXFSDD *dd, char *buf, uint16_t bufsiz);
    INT32 xfs_dopendir_NG(HOSTXFS_DHD *dirh, HOSTXFS_DD *dd, uint16_t tosflag, uint8_t *addrOffset68k);
    INT32 xfs_dopendir(HOST_DIRHANDLE *dirh, uint16_t drv, MXFSDD *dd, uint16_t tosflag);
    INT32 xfs_dreaddir_NG(HOSTXFS_DHD *dirh, uint16_t bufsiz, unsigned char *buf, XATTR *xattr, INT32_BE *xr, uint8_t *addrOffset68k);
    INT32 xfs_dreaddir(HOST_DIRHANDLE *dirh, uint16_t drv,
            uint16_t bufsiz, unsigned char *buf, XATTR *xattr, INT32 *xr);
    INT32 xfs_drewinddir_NG(HOSTXFS_DHD *dirh, uint8_t *addrOffset68k);
    INT32 xfs_drewinddir(HOST_DIRHANDLE *dirh, uint16_t drv);
    INT32 xfs_dclosedir_NG(HOSTXFS_DHD *dirh, uint8_t *addrOffset68k);
    INT32 xfs_dclosedir(HOST_DIRHANDLE *dirh, uint16_t drv);
    INT32 xfs_dpathconf_NG(HOSTXFS_DD *dd, uint16_t which, uint8_t *addrOffset68k);
    INT32 xfs_dpathconf(uint16_t drv, MXFSDD *dd, uint16_t which);
    INT32 xfs_dfree_NG(HOSTXFS_DD *dd, UINT32_BE data[4], uint8_t *addrOffset68k);
    INT32 xfs_dfree(uint16_t drv, INT32 dirID, UINT32 data[4]);
    INT32 xfs_wlabel_NG(HOSTXFS_DD *dd, const unsigned char *name, uint8_t *addrOffset68k);
    INT32 xfs_wlabel(uint16_t drv, MXFSDD *dd, const unsigned char *name);
    INT32 xfs_rlabel_NG(HOSTXFS_DD *dd, unsigned char *buf, uint16_t bufsiz, uint8_t *addrOffset68k);
    INT32 xfs_rlabel(uint16_t drv, MXFSDD *dd, unsigned char *name, uint16_t bufsiz);
    INT32 xfs_readlink_NG(HOSTXFS_DD *dd, const unsigned char *name,
                    unsigned char *buf, uint16_t bufsiz, uint8_t *addrOffset68k);
    INT32 xfs_readlink(uint16_t drv, MXFSDD *dd, const unsigned char *name,
                    unsigned char *buf, uint16_t bufsiz);
    INT32 xfs_dcntl_NG(HOSTXFS_DD *dd, const unsigned char *name, uint16_t cmd, void *pArg, uint8_t *addrOffset68k);
    INT32 xfs_dcntl(uint16_t drv, MXFSDD *dd, const unsigned char *name, uint16_t cmd, void *pArg, uint8_t *addrOffset68k);
    INT32 xfs_symlink_NG(HOSTXFS_DD *dd, const unsigned char *name, const unsigned char *target, uint8_t *addrOffset68k);
    INT32 xfs_symlink(uint16_t drv, MXFSDD *dd, const unsigned char *name, const unsigned char *target);

    // File driver

    INT32 dev_close(HOSTXFS_FD *f);
    INT32 dev_read(HOSTXFS_FD *f, INT32 count, char *buf);
    INT32 dev_write(HOSTXFS_FD *f, INT32 count, const char *buf);
    INT32 dev_stat(HOSTXFS_FD *f, void *unsel, uint16_t rwflag, INT32 apcode);
    INT32 dev_seek(HOSTXFS_FD *f, INT32 pos, uint16_t mode);
    INT32 dev_datime(HOSTXFS_FD *f, UINT16 d[2], uint16_t rwflag);
    INT32 dev_ioctl(HOSTXFS_FD *f, uint16_t cmd, void *buf);
    INT32 dev_getc(HOSTXFS_FD *f, uint16_t mode);
    INT32 dev_getline(HOSTXFS_FD *f, char *buf, INT32 size, uint16_t mode);
    INT32 dev_putc(HOSTXFS_FD *f, uint16_t mode, INT32 val);

    // auxiliary functions

    INT32 hostpath2HostFD(uint16_t drv, HostFD *reldir, uint16_t rel_hhdl,
                         const char *path, int flags,
                         HostHandle_t *hhdl, uint16_t *pdir_drv,
                         char *symlink_target, unsigned *remain_len);
    int _snext(uint16_t drv, int dir_fd, const struct dirent *entry, MX_DTA *dta, char *symlink_target);
    INT32 readAtariSymlink(int dir_fd, uint16_t drv, const char *host_name, unsigned char *buf, uint16_t bufsiz);
    bool handleElink(int dir_fd, uint16_t drv, const char *host_name, char *atari_target, unsigned *remain_len);
};

#endif
