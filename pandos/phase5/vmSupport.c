/******************************* vmSupport.c ***************************************
 *
 *  Module: Virtual Memory Support
 *
 *  This module implements memory management functionality to support
 *  user-level processes using paging. It provides:
 *
 *  - Initialization of the swap pool data structures and swap semaphore.
 *  - Flash memory read/write operations for swapping pages.
 *  - A TLB refill handler for uTLB exceptions.
 *  - A Pager process that services page faults and manages eviction.
 *
 *  Data Structures Used:
 *
 *  - Swap Pool: An array of entries representing physical frames available
 *    for swapping. Each entry holds the owning ASID, page number, and pointer
 *    to the corresponding page table entry.
 *
 *  - Semaphore: A binary semaphore (swapSem) used to enforce mutual exclusion
 *    when accessing and modifying the swap pool.
 *
 *  This module ensures:
 *
 *  - Page faults are resolved using a backing store (flash memory).
 *  - TLB entries are refilled and updated appropriately.
 *  - Swapped-out pages are written to flash before eviction.
 *
 *  Written by Aniket Gauhba & Daniel Chu
 * 
 *************************************************************************************/

#include "../h/vmSupport.h"

int swapSem;                                /* Binary semaphore for swap pool access */
swapPoolEntry_t swapPool[SWAPPOOL_SIZE];    /* Array of swap pool frame descriptors */

extern int devSems[];                       /* Array of device semaphores */
extern pcb_PTR currentProcess;              /* Currently executing process */

/***************************************************************
 *  findFrame - Chooses a Free Frame from Swap Pool (Round-Robin)
 *
 *  This function returns the index of the next available swap
 *  frame using a cyclic allocation policy.
 *
 *  Returns:
 *    - Index (0 to SWAPPOOL_SIZE - 1) of the selected frame.
 ***************************************************************/
HIDDEN int findFrame(void) {
    static int nextFrame = 0;   /* Keeps track of next frame index cyclically */

    int frame = nextFrame;      /* Store current frame index to return*/
    nextFrame = (nextFrame + 1) % SWAPPOOL_SIZE;    /* MOve to next index cyclically */
    return frame;               /* Return the choosen frame */
}


/***************************************************************
 *  flashOp - Performs Read or Write to Flash Device
 *
 *  This function synchronizes with the flash device and performs
 *  either a read or write operation using the given parameters.
 *
 *  Parameters:
 *    - isWrite : 1 for write, 0 for read
 *    - ramAddr : RAM address for data transfer
 *    - flashNo : Flash device number (1-indexed)
 *    - blockNo : Flash block number
 *
 *  Returns:
 *    - Status from the WAITIO syscall.
 ***************************************************************/
HIDDEN int flashOp(int isWrite, void *ramAddr, int flashNo, int blockNo) {
    int status;
    unsigned int deviceReg;

    flashNo--;  /* Convert 1-based to 0-based index */
    deviceReg = DEV_REG_ADDR(FLASHINT, flashNo);    /* Get base address of the flash device */
    
    /* Acquire semaphore for flash */
    SYSCALL(PASSEREN, (int)&devSems[DEV_SEM_INDEX(FLASHINT, flashNo)], 0, 0);
    
    /* Set momory address to be read/write */
    ((device_PTR)deviceReg)->d_data0 = (unsigned int)ramAddr;
    
    disableINTRPT();
    
    /* Issue the command (encoded with block number and operation type) */
    ((device_PTR)deviceReg)->d_command = (blockNo << FLASHBLOCKSHIFT) | (isWrite == TRUE ? DEVCMD_WRITE : DEVCMD_READ);
    
    /* Wait for I/O to complete */
    status = SYSCALL(WAITIO, FLASHINT, flashNo, 0);
    
    enableINTRPT();
    
    /* Release semaphore for flash */
    SYSCALL(VERHOGEN, (int)&devSems[DEV_SEM_INDEX(FLASHINT, flashNo)], 0, 0);
    
    return status;
}

/***************************************************************
 *  occupiedFrame - Handles Victim Frame Eviction
 *
 *  Invalidates the TLB and page table entry for the old frame,
 *  then writes the page contents to the flash backing store.
 *
 *  Parameters:
 *    - frame: Index of the frame in the swap pool to evict.
 ***************************************************************/
HIDDEN void occupiedFrame (int frame) {
    pteEntry_PTR oldPte;
    int oldBlock;

    /* Get page table entry of current frame*/
    oldPte = swapPool[frame].pageTableEntry;
    
    /* calculate flash black number */
    oldBlock = swapPool[frame].pageNumber % PGPERPROC;
    
    /* Invalidate victim page */
    disableINTRPT();
    oldPte->entryLO &= ~VALIDON;    /* Clear valid bit */
    TLBCLR();                       /* Flush entire TLB*/                      
    enableINTRPT();
    
    /* Write old frame to flash backing store */
    flashOp(TRUE, (void *)(SWAPPOOL_START + (PAGESIZE * frame)), 
            swapPool[frame].asid, oldBlock);
}

/***************************************************************
 *  uTLB_RefillHandler - Handles TLB Misses for U-procs
 *
 *  Fetches the missing page's PTE and writes the TLB entry,
 *  then resumes user execution.
 ***************************************************************/
void uTLB_RefillHandler(void) {
    state_PTR savedState;
    pteEntry_PTR pte;
    unsigned int missingPage, index;
    
    savedState = (state_PTR)BIOSDATAPAGE;   /* Get state causing exception */
    
    missingPage = (savedState->s_entryHI & VPNMASK) >> VPNSHIFT;    /* Extarct VPN */
    
    index = missingPage % PGPERPROC; /* Index pin page table */
    
    /* locate the correct Page Table entry */
    pte = &currentProcess->p_supportStruct->sup_privatePgTbl[index];
    
    /* load TLB */
    setENTRYHI(pte->entryHI);
    setENTRYLO(pte->entryLO);
    TLBWR();
    
    /* Resume user process */
    LDST(savedState);
}

/***************************************************************
 *  initSwapStructs - Initializes Swap Pool and Semaphore
 *
 *  Sets up all entries in the swap pool as free and initializes
 *  the binary semaphore used to protect swap pool access.
 ***************************************************************/
void initSwapStructs(void) {
    int i;

    swapSem = 1;    /* unlock semaphore (binary mutex) */

    for (i = 0; i < SWAPPOOL_SIZE; ++i) {
        swapPool[i].asid = FREE;            /* Mark frame as free*/
        swapPool[i].pageNumber = 0;         /* Reset page number */
        swapPool[i].pageTableEntry = NULL;  /* No valid page table entry */
    }
}

/***************************************************************
 *  Pager - Handles Page Fault Exceptions
 *
 *  This function is executed by the Pager process. It resolves
 *  TLB exceptions by loading the requested page from flash
 *  into RAM and updating the page table and TLB accordingly.
 ***************************************************************/
void Pager(void) {
    support_PTR supportStruct;
    unsigned int cause, entryHI, missingPage;
    int frame, index;
    pteEntry_PTR pte;

    /* Get current process support struct */
    supportStruct = (support_PTR)SYSCALL(GETSUPPORTPTR, 0, 0, 0);
    
    /* Get exception cause*/
    cause = supportStruct->sup_exceptState[PGFAULTEXCEPT].s_cause;
    
    /* If TLB mod mod exception, treat as illegal*/
    if (((cause & GETEXECCODE) >> CAUSESHIFT) == TLBMOD) {
        programTrapHandler();
        return;
    }
    
    /* Azquire swap pool lock */
    SYSCALL(PASSEREN, (int)&swapSem, 0, 0);
    
    /* Read faulting EntryHI */
    entryHI = supportStruct->sup_exceptState[PGFAULTEXCEPT].s_entryHI;
    
    /* Get missing VPN */
    missingPage = (unsigned int)(entryHI & VPNMASK) >> VPNSHIFT;
    
    /* Compute index into private page table */
    index = missingPage % PGPERPROC;

    /* Get target PTE */
    pte = &supportStruct->sup_privatePgTbl[index];
    
    /* Choose a frame to load page into */
    frame = findFrame();
    
    /* Evict current page if occupied */
    if (swapPool[frame].asid != FREE) {
        occupiedFrame(frame);
    }
    
    /* Load page from flash */
    flashOp(FALSE, (void *)(SWAPPOOL_START + (PAGESIZE * frame)), 
            supportStruct->sup_asid, index);
    
    /* Update swap pool metadata */
    swapPool[frame].asid = supportStruct->sup_asid;
    swapPool[frame].pageNumber = index;
    swapPool[frame].pageTableEntry = pte;
    
    /* Mark page valid and update PFN atomically */
    disableINTRPT();
    pte->entryLO = (((SWAPPOOL_START + (PAGESIZE * frame)) >> VPNSHIFT) << PFNSHIFT) | VALIDON | ENTRYLO_DIRTY;
    TLBCLR(); /* Clear stale TLB*/
    enableINTRPT();
    
    /* Release swap pool lock */
    SYSCALL(VERHOGEN, (int)&swapSem, 0, 0);

    /* Return to user mode */
    LDST(&supportStruct->sup_exceptState[PGFAULTEXCEPT]);
}