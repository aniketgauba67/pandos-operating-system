#ifndef _DEVICESUPPORTDMA_H_
#define _DEVICESUPPORTDMA_H_

/************************** DEVICESUPPORTDMA.H ******************************
 *
 *  The externals declaration file for the DMA Device Support Module.
 *
 *  This module provides SYSCALL-level interfaces and internal kernel 
 *  support for performing block-based I/O operations on disk and flash 
 *  devices using DMA. It handles user-space interactions via SYS14–SYS17 
 *  and supports paging operations on the backing store disk (DISK0).
 *
 *  Written by Aniket Gauba & Daniel Chu
 */

#include "../h/const.h"
#include "../h/types.h"

#if __has_include("/usr/include/umps3/umps/libumps.h")
#include "/usr/include/umps3/umps/libumps.h"
#else
#include "/usr/local/include/umps3/umps/libumps.h"
#endif

/* ============================== */
/* External Interface (SYSCALLs)  */
/* ============================== */

/* SYS14 - Writes from U-proc space to a disk sector */
int diskPut(void *virtAddr, int diskNo, int sectNo);

/* SYS15 - Reads from a disk sector into U-proc space */
int diskGet(void *virtAddr, int diskNo, int sectNo);

/* SYS16 - Writes from U-proc space to a flash block */
int flashPut(void *virtAddr, int flashNo, int blockNo);

/* SYS17 - Reads from a flash block into U-proc space */
int flashGet(void *virtAddr, int flashNo, int blockNo);


/* ============================== */
/* Internal Kernel Utilities      */
/* ============================== */

/* Issues direct I/O operation on disk or flash device */
int performDeviceIO(int deviceNo, int blockNo, memaddr buffer, int isFlash, int isWrite);

/* Performs a paging read/write from the backing store (DISK0) */
int backingStoreDiskOp(int asid, int pageNo, memaddr buffer, int isWrite);

/**************************************************************************/

#endif /* _DEVICESUPPORTDMA_H_ */
