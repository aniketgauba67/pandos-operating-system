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
    for (i = 0; i < STATEREGNUM; i++) {
        state->s_reg[i] = 0;
    }
    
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
    if (rc < 0) {
        PANIC();
    }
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

    /* Initailize swap pool and backing store structures */
    initSwapStructs();

    initADLStructs();
    
    /* Initialize device semaphores to unlocked state */
    for (i = 0; i < DEVSEM_COUNT; i++) {
        devSems[i] = 1;
    }
    
    createDelayDaemon();
    
    /* Initialize master synchronization semaphore to 0 */
    masterSem = 0;
    
    /* Create and launch all U-procs */
    for (i = 1; i <= UPROCMAX; i++) {
        initUProc(i);
    }
    
    /* Block untill all U-procs signal completion */
    for (i = 0; i < UPROCMAX; i++) {
        SYSCALL(PASSEREN, (int)&masterSem, 0, 0);
    }

    /* Terminate kernal/root process */
    SYSCALL(TERMINATEPROCESS, 0, 0, 0);
}

/***************************************************************
 *  disableINTRPT - Disables Global Interrupts
 *
 *  Clears the IEC bit in the STATUS register, disabling all 
 *  interrupt lines.
 ***************************************************************/
void disableINTRPT (void) {
    /* Clear IEC bit in STATUS register */
    setSTATUS(getSTATUS() & ~STATUS_IEc);
}

/***************************************************************
 *  enableINTRPT - Enables Global Interrupts
 *
 *  Sets the IEC bit in the STATUS register, enabling interrupt 
 *  handling by the processor.
 ***************************************************************/
void enableINTRPT (void) {
    /* Set IEC bit in STATUS register */
    setSTATUS(getSTATUS() | STATUS_IEc);
}