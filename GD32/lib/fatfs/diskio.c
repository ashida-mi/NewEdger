/*-----------------------------------------------------------------------*/
/* Low level disk I/O module SKELETON for FatFs     (C)ChaN, 2019        */
/*-----------------------------------------------------------------------*/
/* If a working storage control module is available, it should be        */
/* attached to the FatFs via a glue function rather than modifying it.   */
/* This is an example of glue functions to attach various exsisting      */
/* storage control modules to the FatFs module with a defined API.       */
/*-----------------------------------------------------------------------*/

#include "ff.h"         /* Obtains integer types */
#include "diskio.h"     /* Declarations of disk functions */

/* Definitions of physical drive number for each drive */
#define DEV_SD      0   /* Example: Map SD to physical drive 0 */
#define DEV_USB     1   /* Example: Map USB MSD to physical drive 1 */

/* external functions for SDIO */
extern DSTATUS sd_disk_initialize(void);
extern DSTATUS sd_disk_status(void);
extern DRESULT sd_disk_read(BYTE *buff, DWORD sector, UINT count);
extern DRESULT sd_disk_write(const BYTE *buff, DWORD sector, UINT count);
extern DRESULT sd_disk_ioctl(BYTE ctrl, void *buff);

/* external functions for MSC */
extern DSTATUS msc_disk_initialize(void);
extern DSTATUS msc_disk_status(void);
extern DRESULT msc_disk_read(BYTE *buff, DWORD sector, UINT count);
extern DRESULT msc_disk_write(const BYTE *buff, DWORD sector, UINT count);
extern DRESULT msc_disk_ioctl(BYTE ctrl, void *buff);

/*-----------------------------------------------------------------------*/
/* Get Drive Status                                                      */
/*-----------------------------------------------------------------------*/

/* Physical drive nmuber to identify the drive */
DSTATUS disk_status(BYTE pdrv)
{
    switch (pdrv) {
        case DEV_SD:
            return sd_disk_status();

        case DEV_USB:
            return msc_disk_status();
    }

    return STA_NOINIT;
}

/*-----------------------------------------------------------------------*/
/* Inidialize a Drive                                                    */
/*-----------------------------------------------------------------------*/

DSTATUS disk_initialize(BYTE pdrv)
{
    switch (pdrv) {
        case DEV_SD:
            return sd_disk_initialize();

        case DEV_USB:
            return msc_disk_initialize();
    }

    return STA_NOINIT;
}

/*-----------------------------------------------------------------------*/
/* Read Sector(s)                                                        */
/* Physical drive nmuber to identify the drive */
/* Data buffer to store read data */
/* Start sector in LBA */
/* Number of sectors to read */
/*-----------------------------------------------------------------------*/

DRESULT disk_read (BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    switch (pdrv) {
        case DEV_SD:
            return sd_disk_read(buff, sector, count);

        case DEV_USB:
            return msc_disk_read(buff, sector, count);
    }

    return RES_PARERR;
}

/*-----------------------------------------------------------------------*/
/* Write Sector(s)                                                       */
/* Physical drive nmuber to identify the drive */
/* Data buffer to store read data */
/* Start sector in LBA */
/* Number of sectors to read */
/*-----------------------------------------------------------------------*/

#if FF_FS_READONLY == 0

DRESULT disk_write (BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    switch (pdrv) {
        case DEV_SD:
            return sd_disk_write(buff, sector, count);

        case DEV_USB:
            return msc_disk_write(buff, sector, count);
    }

    return RES_PARERR;
}

#endif


/*-----------------------------------------------------------------------*/
/* Miscellaneous Functions                                               */
/* Physical drive nmuber (0..) */
/* Control code */
/* Buffer to send/receive control data */
/*-----------------------------------------------------------------------*/

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    switch (pdrv) {
    case DEV_SD:
        return sd_disk_ioctl(cmd, buff);

    case DEV_USB:
        return msc_disk_ioctl(cmd, buff);
    }

    return RES_PARERR;
}
