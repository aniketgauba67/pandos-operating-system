/****************************************************************************
 *
 * deviceSupportDMA.c
 *
 * This module implements Pandos Phase 4 support for DMA-based device I/O,
 * handling SYSCALLs:
 *   - SYS14: DISK_PUT
 *   - SYS15: DISK_GET
 *   - SYS16: FLASH_PUT
 *   - SYS17: FLASH_GET
 *
 * These routines manage synchronous I/O for both disk and flash devices via
 * device registers and per-device DMA buffers. User memory data is copied
 * to/from kernel-reserved DMA frames before triggering the device operation.
 *
 * Features:
 * - Logical address safety checks
 * - Device register protection via support-level semaphores
 * - Geometry-aware disk addressing
 * - Unified memory-safe I/O interface
 *
 * Written by Aniket Gauba & Daniel Chu
 *
 ****************************************************************************/
#include "../h/deviceSupportDMA.h"

extern int devSems[];       /* Device semaphores (indexed by device) */
extern void *dmaBuffers;    /* Base address of all DMA buffers */

/***************************************************************
 * memcpy - Performs a byte-wise memory copy from source to destination.
 *
 * Copies `size` bytes from the address `src` to the address `dest`.
 * Used internally for copying data between U-proc memory and DMA buffers.
 ***************************************************************/
HIDDEN void memcpy(void *dest, void *src, unsigned int size) {
    unsigned int i;
    char *d = (char *)dest; /* Cast destination pointer to byte-wise access */
    char *s = (char *)src;  /* Cast source pointer to byte-wise access */

    /* Copy one byte at a time from src to dest */
    for (i = 0; i < size; i++) d[i] = s[i];
}

/***************************************************************
 * getDiskCoords - Translates a logical sector number to cylinder/head/sector.
 *
 * Uses geometry from the disk device register (DATA1) to compute physical
 * coordinates needed for a disk seek or read/write operation.
 *
 * Returns TRUE if coordinates are valid and fills the output pointers.
 * Returns FALSE if the sector number is invalid.
 ***************************************************************/
HIDDEN int getDiskCoords(device_t *diskDev, int sectNo, int *cylinder, int *head, int *sector) {
    unsigned int diskGeometry;
    unsigned int maxCylinder, maxHead, maxSector;
    
    /* Read encoded geometry data from DATA1 register */
    diskGeometry = diskDev->d_data1;
    
     /* Extract cylinder count from bits [31:16] */
    maxCylinder = (diskGeometry >> MAXCYLINDERSHIFT) & MAXCYLINDERMASK;

    /* Extract head count from bits [15:8] */
    maxHead = (diskGeometry >> MAXHEADSHIFT) & MAXDISKMASK;

     /* Extract sector count from bits [7:0] */
    maxSector = diskGeometry & MAXDISKMASK;
    
    /* Validate sector number against total number of available sectors */
    if (sectNo < 0 || sectNo >= maxCylinder * maxHead * maxSector) return FALSE;
    
    /* Compute cylinder from the sector number */
    *cylinder = sectNo / (maxHead * maxSector);

    /* Reduce sector number to within one cylinder */
    sectNo = sectNo % (maxHead * maxSector);

    /* Compute head within the cylinder */
    *head = sectNo / maxSector;

    /* Compute sector within the head */
    *sector = sectNo % maxSector;
    
    return TRUE;
}

/***************************************************************
 * validateUserAccess - Checks if a U-proc is allowed to perform the I/O.
 *
 * Ensures a user process does not:
 *  - Access an uninstalled device.
 *  - Access a flash block reserved for backing store (0–31).
 *  - Access another process’s flash device.
 *  - Perform disk operations on DISK0 (reserved).
 *
 * Parameters:
 *   - asid     : ASID of calling process.
 *   - deviceNo : Device number (0–7).
 *   - blockNo  : Flash block or disk sector number.
 *   - isFlash  : TRUE for flash, FALSE for disk.
 *
 * Returns:
 *   - TRUE if access is valid.
 *   - FALSE otherwise.
 ***************************************************************/
HIDDEN int validateUserAccess(int asid, int deviceNo, int blockNo, int isFlash) {
    device_t *deviceReg;
    
    /* Validate device number is within range [0-7] */
    if (deviceNo < 0 || deviceNo >= DEVPERINT) return FALSE;
    
    /* Device-specific validations */
    if (isFlash) {
        deviceReg = (device_t *)(DEV_REG_ADDR(FLASHINT, deviceNo));
        
        /* Ensure flash device is installed */
        if (deviceReg->d_status == UNINSTALLED) return FALSE;
        
        /* Validate block number is within capacity */
        if (blockNo < 0 || blockNo >= deviceReg->d_data1) return FALSE;
        
        /* Protect backing store region (blocks 0-31) from user access */
        if (blockNo < PGPERPROC) return FALSE;
        
        /* Restrict access to only the process's assigned flash device */
        if (deviceNo != (asid - 1)) return FALSE;
    }
    else {
        /* Protect DISK0 (used as backing store) from user access */
        if (deviceNo == 0) return FALSE;
        
        deviceReg = (device_t *)(DEV_REG_ADDR(DISKINT, deviceNo));
        
        /* Ensure disk device is installed */
        if (deviceReg->d_status == UNINSTALLED) return FALSE;
    }
    
    return TRUE;
}

/***************************************************************
 * performDeviceIO - Performs actual I/O on disk or flash device.
 *
 * Handles both the seek (for disks) and the read/write I/O operation.
 * Assumes all parameters are valid and calling context has synchronized access.
 *
 * Parameters:
 *   - deviceNo : Device number (0–7).
 *   - blockNo  : Sector or block number to access.
 *   - buffer   : Physical address of the DMA buffer.
 *   - isFlash  : TRUE if flash device, FALSE if disk.
 *   - isWrite  : TRUE for write, FALSE for read.
 *
 * Returns:
 *   - READY on success.
 *   - Negative error code on failure.
 ***************************************************************/
int performDeviceIO(int deviceNo, int blockNo, memaddr buffer, int isFlash, int isWrite) {
    int status, intLine, operation;
    device_t *deviceReg;
    
    /* Configure based on device type */
    if (isFlash) {
        intLine = FLASHINT;
        deviceReg = (device_t *)(DEV_REG_ADDR(FLASHINT, deviceNo));
        operation = isWrite ? FLASHWRITE : FLASHREAD;
        
        /* Set buffer address in DATA0 */
        deviceReg->d_data0 = buffer;
        
        /* Issue flash command atomically with wait */
        DISABLE_INTRPT;
        deviceReg->d_command = (blockNo << FLASHBLOCKSHIFT) | operation;
        status = SYSCALL(WAITIO, intLine, deviceNo, 0);
        ENABLE_INTRPT;
    }
    else {
        intLine = DISKINT;
        deviceReg = (device_t *)(DEV_REG_ADDR(DISKINT, deviceNo));
        operation = isWrite ? DISKWRITE : DISKREAD;
        
        int cylinder, head, sector;
        
        /* Get physical disk coordinates */
        if (!getDiskCoords(deviceReg, blockNo, &cylinder, &head, &sector)) return FAIL;
        
        /* ---- DISK SEEK PHASE ---- */
        DISABLE_INTRPT;
        deviceReg->d_command = (cylinder << SEEKCYLINDERSHIFT) | SEEKCYLINDER;
        status = SYSCALL(WAITIO, intLine, deviceNo, 0);
        ENABLE_INTRPT;
        
        if (status != READY) return -status;
        
        /* ---- DISK READ/WRITE PHASE ---- */
        deviceReg->d_data0 = buffer;
        
        DISABLE_INTRPT;
        deviceReg->d_command = (head << RWHEADSHIFT) | (sector << RWSECTORSHIFT) | operation;
        status = SYSCALL(WAITIO, intLine, deviceNo, 0);
        ENABLE_INTRPT;
        
        if (status != READY) return -status;
    }
    
    return status;
}

/***************************************************************
 * deviceOperation - Validated I/O syscall interface for U-procs.
 *
 * Wraps flash/disk access with user-level address validation,
 * DMA buffer copying, and device semaphore control.
 *
 * Parameters:
 *   - virtAddr : User-space virtual address.
 *   - deviceNo : Device number (0–7).
 *   - blockNo  : Block/sector number.
 *   - isFlash  : TRUE if flash, FALSE if disk.
 *   - isWrite  : TRUE to write, FALSE to read.
 *
 * Returns:
 *   - READY on success.
 *   - FAIL or device error code on failure.
 ***************************************************************/

HIDDEN int deviceOperation(void *virtAddr, int deviceNo, int blockNo, int isFlash, int isWrite) {
    int status, semIndex, dmaBufferOffset;
    void *dmaBuffer;
    support_PTR supportStruct;
    
    /* Get support structure to verify ASID */
    supportStruct = (support_PTR)SYSCALL(GETSUPPORTPTR, 0, 0, 0);
    
    /* Validate operation parameters */
    if (!validateUserAccess(supportStruct->sup_asid, deviceNo, blockNo, isFlash)) return FAIL;
    
    /* Calculate device-specific information */
    if (isFlash) {
        semIndex = DEV_SEM_INDEX(FLASHINT, deviceNo);
        dmaBufferOffset = (deviceNo + DEVPERINT) * PAGESIZE;
    } else {
        semIndex = DEV_SEM_INDEX(DISKINT, deviceNo);
        dmaBufferOffset = deviceNo * PAGESIZE;
    }
    
    /* Get DMA buffer address for this device */
    dmaBuffer = (void *)((unsigned int)dmaBuffers + dmaBufferOffset);
    
    /* Acquire semaphore for this device */
    SYSCALL(PASSEREN, (int)&devSems[semIndex], 0, 0);
    
    /* If writing, copy from user space to DMA buffer */
    if (isWrite) memcpy(dmaBuffer, virtAddr, PAGESIZE);
    
    /* Perform the actual I/O operation */
    status = performDeviceIO(deviceNo, blockNo, (memaddr)dmaBuffer, isFlash, isWrite);
    
    /* If reading and successful, copy from DMA buffer to user space */
    if (!isWrite && status == READY) memcpy(virtAddr, dmaBuffer, PAGESIZE);
    
    /* Release device semaphore */
    SYSCALL(VERHOGEN, (int)&devSems[semIndex], 0, 0);
    
    return status;
}

/***************************************************************
 * backingStoreDiskOp - Performs direct I/O on backing store (DISK0).
 *
 * Used internally for paging (SYS5) or initialization. Skips all user-level
 * validation. Translates (ASID, page) into disk sector and uses raw disk ops.
 *
 * Parameters:
 *   - asid     : Process ASID (1–8).
 *   - pageNo   : Virtual page number (0–31).
 *   - buffer   : Physical address of DMA buffer.
 *   - isWrite  : TRUE for write, FALSE for read.
 *
 * Returns:
 *   - READY on success.
 *   - FAIL or device error code otherwise.
 ***************************************************************/
int backingStoreDiskOp(int asid, int pageNo, memaddr buffer, int isWrite) {
    int diskSector, status, semIndex;
    device_t *diskDev;
    int cylinder, head, sector;
    
    /* Calculate disk sector based on ASID and page number */
    diskSector = ((asid - 1) * PGPERPROC) + pageNo;
    
    /* Get disk device register */
    diskDev = (device_t *)(DEV_REG_ADDR(DISKINT, 0));
    
    /* Calculate physical disk coordinates */
    if (!getDiskCoords(diskDev, diskSector, &cylinder, &head, &sector)) return FAIL;
    
    /* Acquire semaphore for DISK0 */
    semIndex = DEV_SEM_INDEX(DISKINT, 0);
    SYSCALL(PASSEREN, (int)&devSems[semIndex], 0, 0);
    
    /* Perform disk operation directly (no user validation) */
    status = performDeviceIO(0, diskSector, buffer, FALSE, isWrite);
    
    /* Release semaphore */
    SYSCALL(VERHOGEN, (int)&devSems[semIndex], 0, 0);
    
    return status;
}

/***************************************************************
 * diskPut - SYSCALL 14 wrapper
 * 
 * Initiates a DMA write to a disk sector from user space.
 * Parameters:
 *   - virtAddr: logical address of source data (user space)
 *   - diskNo: target disk device number [0–7]
 *   - sectNo: disk sector number to write into
 *
 * Returns:
 *   - READY on success
 *   - FAIL or error code otherwise
 ***************************************************************/
int diskPut(void *virtAddr, int diskNo, int sectNo) {
    return deviceOperation(virtAddr, diskNo, sectNo, FALSE, TRUE);  /*isFlash = FALSE, isWrite = TRUE*/
}

/***************************************************************
 * diskGet - SYSCALL 15 wrapper
 *
 * Initiates a DMA read from a disk sector into user space.
 * Parameters:
 *   - virtAddr: logical address of destination buffer (user space)
 *   - diskNo: source disk device number [0–7]
 *   - sectNo: disk sector number to read from
 *
 * Returns:
 *   - READY on success
 *   - FAIL or error code otherwise
 ***************************************************************/
int diskGet(void *virtAddr, int diskNo, int sectNo) {
    return deviceOperation(virtAddr, diskNo, sectNo, FALSE, FALSE); /* isFlash = FALSE, isWrite = FALSE */
}

/***************************************************************
 * flashPut - SYSCALL 16 wrapper
 *
 * Initiates a DMA write to a flash block from user space.
 * Parameters:
 *   - virtAddr: logical address of source data (user space)
 *   - flashNo: target flash device number [0–7]
 *   - blockNo: flash block number to write into
 *
 * Returns:
 *   - READY on success
 *   - FAIL or error code otherwise
 ***************************************************************/
int flashPut(void *virtAddr, int flashNo, int blockNo) {
    return deviceOperation(virtAddr, flashNo, blockNo, TRUE, TRUE); /* isFlash = TRUE, isWrite = TRUE */
}

/***************************************************************
 * flashGet - SYSCALL 17 wrapper
 *
 * Initiates a DMA read from a flash block into user space.
 * Parameters:
 *   - virtAddr: logical address of destination buffer (user space)
 *   - flashNo: source flash device number [0–7]
 *   - blockNo: flash block number to read from
 *
 * Returns:
 *   - READY on success
 *   - FAIL or error code otherwise
 ***************************************************************/
int flashGet(void *virtAddr, int flashNo, int blockNo) {
    return deviceOperation(virtAddr, flashNo, blockNo, TRUE, FALSE); /* isFlash = TRUE, isWrite = FALSE */
}
