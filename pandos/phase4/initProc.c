/******************************* initProc.c *********************************
 *
 *  Module: Initial Process and U-Procs Setup
 *
 *  This module initializes the Phase 3 environment, including:
 *    - Virtual memory support structures
 *    - ASID-specific user process setup
 *    - Exception handling contexts for each U-proc
 *    - Page table preparation
 *    - Semaphore initialization for devices and a master sync
 *
 *  The module provides:
 *  
 *  - `test` (the entry point for kernel-level setup of user processes)
 *  - `initUProc`: Initializes a user-level process with proper context and page table
 *  - `disableINTRPT` and `enableINTRPT`: Control global interrupt enable bit
 *
 *  Written by Aniket Gauhba & Daniel Chu
 *
 *****************************************************************************/

#include "../h/initProc.h"

int devSems[DEVSEM_COUNT];  /* Array of device semaphores */
int masterSem;              /* Semaphore to sync all U-procs at exit */
void *dmaBuffers;           /* Pointer to reserved DMA buffer region */

/***************************************************************
 * directDeviceOp - Performs a raw I/O operation on flash or disk.
 *
 * Abstracts semaphore acquisition and release around a single device I/O
 * operation. This is used for initialization-time reads/writes where
 * user-space memory translation is not involved.
 *
 * Parameters:
 *   - deviceNo : Flash or disk device number (0–7)
 *   - blockNo  : Block (flash) or sector (disk) number
 *   - buffer   : Physical address of the DMA buffer to use
 *   - isFlash  : TRUE for flash device, FALSE for disk
 *   - isWrite  : TRUE for write operation, FALSE for read
 *
 * Returns:
 *   - READY on success
 *   - Error code otherwise (e.g. negative value from I/O SYSCALL)
 ***************************************************************/
HIDDEN int directDeviceOp(int deviceNo, int blockNo, memaddr buffer, int isFlash, int isWrite) {
    int semIndex, status;

    /* Select correct device semaphore based on device type */
    semIndex = isFlash ? DEV_SEM_INDEX(FLASHINT, deviceNo) : DEV_SEM_INDEX(DISKINT, deviceNo);
    
    /* Acquire semaphore */
    SYSCALL(PASSEREN, (int)&devSems[semIndex], 0, 0);
    
    /* Perform device I/O */
    status = performDeviceIO(deviceNo, blockNo, buffer, isFlash, isWrite);
    
    /* Release semaphore */
    SYSCALL(VERHOGEN, (int)&devSems[semIndex], 0, 0);
    
    return status;
}

/***************************************************************
 * copyFlashToDisk - Loads a U-proc's backing store from flash to disk.
 *
 * During process initialization, copies the contents of a flash device
 * assigned to a U-proc to a region on disk (DISK0) reserved for that U-proc.
 * Each U-proc gets 32 sectors on DISK0 starting at (ASID-1) * 32.
 *
 * The function copies:
 *   - 31 blocks (text + data) from flash[0..30]
 *   - Initializes the stack sector (disk[31]) with zeros.
 *   - Panics the system on any I/O failure or invalid device.
 * Parameters:
 *   - asid : The ASID of the process [1–8]
 ***************************************************************/
HIDDEN void copyFlashToDisk(int asid) {
    int i, flashNo, diskSector, status;
    void *dmaBuffer;
    device_t *diskDev;
    
    flashNo = asid - 1;  /* Flash device corresponds to ASID-1 */
    diskSector = (asid - 1) * PGPERPROC;   /* Calculate base sector on DISK0 for this U-proc's 32-sector region */

    /* Verify DISK0 is installed */
    diskDev = (device_t *)(DEV_REG_ADDR(DISKINT, 0));
    if (diskDev->d_status == UNINSTALLED) PANIC();
    
    /* Use process's flash device's DMA buffer */
    dmaBuffer = (void *)((unsigned int)dmaBuffers + flashNo * PAGESIZE);
    
    /* Copy the first 31 blocks (text/data pages) from flash to disk */
    for (i = 0; i < TEXT_PAGES; i++) {
        /* Read from flash using direct access */
        status = directDeviceOp(flashNo, i, (memaddr)dmaBuffer, TRUE, FALSE);
        if (status != READY) PANIC();
        
        /* Write to disk using direct access */
        status = directDeviceOp(0, diskSector + i, (memaddr)dmaBuffer, FALSE, TRUE);
        if (status != READY) PANIC();
    }

    /* Initialize stack page on disk (no need to read from flash) */
    status = directDeviceOp(0, diskSector + STACK_PAGE_IDX, (memaddr)dmaBuffer, FALSE, TRUE);
    if (status != READY) PANIC();
}

/***************************************************************
 *  setupProcessorState - Initializes User-Level State
 *
 *  Configures the processor state for a U-proc, including:
 *    - Zeroing registers
 *    - Setting PC, SP, Status, and EntryHI with ASID
 *
 *  Parameters:
 *    - state: Pointer to a state_t struct to initialize
 *    - asid : ASID for the U-proc
 ***************************************************************/
HIDDEN void setupProcessorState(state_PTR state, int asid) {
    int i;
    
    /* Clear all general-purpose registers */
    for (i = 0; i < STATEREGNUM; i++) state->s_reg[i] = 0;
    
    /* Reset key control/status fields */
    state->s_entryHI = 0;
    state->s_cause = 0;
    state->s_status = 0;
    state->s_pc = 0;
    
    /* Set PC and T9 to user text entry point */   
    state->s_pc = state->s_t9 = UTEXT_ADDR;
    
    /* Set stack pointer to top of KUSEG stack */
    state->s_sp = KSTACKPAGE;

    /* Enable interrupts, timer, and user mode */
    state->s_status = ALLOFF | STATUS_IEp | STATUS_KUp | STATUS_TE;

    /* Assign Address Space Identifier */
    state->s_entryHI = asid << ASIDSHIFT;
}

/***************************************************************
 *  setupExceptionContext - Initializes Exception Context
 *
 *  Sets up a `context_t` structure used for exception handling
 *  in support-level processes.
 *
 *  Parameters:
 *    - context: Pointer to the exception context to initialize
 *    - pc     : Program counter for handler
 *    - sp     : Stack pointer for handler
 ***************************************************************/
HIDDEN void setupExceptionContext(context_PTR context, memaddr pc, memaddr sp) {
    /* Enable kernel mode local timer, and coprocessor 0 */
    context->c_status = ALLOFF | STATUS_IEc | STATUS_TE | STATUS_CU0;

    /* Set the hnadler PC and stack pointer */
    context->c_pc = pc;
    context->c_stackPtr = sp;
}


/***************************************************************
 *  setupPgTbl - Initializes Page Table for a U-proc
 *
 *  Sets up the private page table with:
 *    - Writable but invalid text/data pages
 *    - Writable but invalid stack page
 *
 *  Parameters:
 *    - pgTbl: Pointer to the page table
 *    - asid : Address Space Identifier
 ***************************************************************/
HIDDEN void setupPgTbl(pteEntry_PTR pgTbl, int asid) {
    int i;
    
    /* Set up invalid but writable text/data pages */
    for (i = 0; i < TEXT_PAGES; i++) {
        pgTbl[i].entryHI = ((VPNBASE + i) << VPNSHIFT) | (asid << ASIDSHIFT);
        pgTbl[i].entryLO = ENTRYLO_DIRTY;
    }
    
    /* Set up invalid but writable stack page */
    pgTbl[STACK_PAGE_IDX].entryHI = (VPNSTACKPAGE << VPNSHIFT) | (asid << ASIDSHIFT);
    pgTbl[STACK_PAGE_IDX].entryLO = ENTRYLO_DIRTY;
}

/***************************************************************
 *  initUProc - Initializes a Single U-proc
 *
 *  Allocates and initializes the support structure, processor
 *  state, page table, and exception handlers for a U-proc.
 *  Then creates the process via SYSCALL.
 *
 *  Parameters:
 *    - asid: ASID to assign to the new user process
 *
 *  If creation fails, triggers PANIC().
 ***************************************************************/
HIDDEN void initUProc(int asid) {
    static support_t supportStructs[UPROCMAX + 1]; /* Static array for U-proc support structs */
    state_t procState;
    support_PTR suppPtr;
    int rc;
    
    /* Get pointer to this U-proc's suppoprt struct */
    suppPtr = &supportStructs[asid];
    suppPtr->sup_asid = asid;

    suppPtr->sup_privateSem = 0;

    /* Initialize processor state and contexts*/
    setupProcessorState(&procState, asid);
    
    setupExceptionContext(&suppPtr->sup_exceptContext[PGFAULTEXCEPT], 
                         (memaddr)Pager, 
                         (memaddr)&(suppPtr->sup_stackTLB[STACK_END_IDX]));
    
    setupExceptionContext(&suppPtr->sup_exceptContext[GENERALEXCEPT], 
                         (memaddr)generalExceptionHandler, 
                         (memaddr)&(suppPtr->sup_stackGen[STACK_END_IDX]));
    
    setupPgTbl(suppPtr->sup_privatePgTbl, asid);
    
    /* Create user process, panic if failed */
    rc = SYSCALL(CREATEPROCESS, (int)&procState, (int)suppPtr, 0);
    if (rc < 0) PANIC();
}

/***************************************************************
 *  test - Kernel Entry Point
 *
 *  Initializes:
 *    - Device semaphores
 *    - Master synchronization semaphore
 *    - Virtual memory swap structures
 *    - All U-procs (from ASID 1 to UPROCMAX)
 * 
 *  After launching all U-procs, blocks on `masterSem` until 
 *  all children complete, then terminates the process.
 ***************************************************************/
void test(void) {
    int i;

    /* Initialize pointer to DMA buffer region for device I/O */
    dmaBuffers = (void *)(SWAPPOOL_START + SWAPPOOL_SIZE * PAGESIZE);

    /* Initailize swap pool and backing store structures */
    initSwapStructs();

    /* Initialize Active Delay List (ADL) structures for process delay handling */
    initADLStructs();
    
    /* Initialize device semaphores to unlocked state */
    for (i = 0; i < DEVSEM_COUNT; i++) devSems[i] = 1;
    
    /* Initialize master synchronization semaphore to 0 */
    masterSem = 0;
    
    /* Copy each process's flash image to DISK0 */
    for (i = 1; i <= UPROCMAX; i++) copyFlashToDisk(i);

    /* Create the Delay Daemon process to handle delayed process wakeups */
    createDelayDaemon();

    /* Create and launch all U-procs */
    for (i = 1; i <= UPROCMAX; i++) initUProc(i);
    
    /* Block untill all U-procs signal completion */
    for (i = 0; i < UPROCMAX; i++) SYSCALL(PASSEREN, (int)&masterSem, 0, 0);

    /* Terminate kernal/root process */
    SYSCALL(TERMINATEPROCESS, 0, 0, 0);
}