/******************************* initial.c ************************************
 *
 *  Module: System Initialization
 *
 *  This module is responsible for initializing the system, setting up 
 *  exception handlers, and creating the first process.
 *
 *  The module provides:
 *
 *  - Initialization of global system variables.
 *  - Setting up the exception handling mechanism.
 *  - Creating and starting the first user process.
 *  - Initializing the process scheduler.
 *
 *  Data Structures Used:
 *
 *  - `readyQueue`      : Queue of processes ready for execution.
 *  - `currentProcess`  : Pointer to the currently executing process.
 *  - `processCount`    : Total number of active processes.
 *  - `softBlockedCount`: Number of processes waiting for device I/O.
 *  - `devSemaphore[]`  : Array of semaphores for device synchronization.
 *  - `startTOD`        : Start time of the current process.
 *  - `exceptState`     : Pointer to the exception state.
 *
 *  This module ensures:
 *
 *  - Proper setup of system-level structures and exception handling.
 *  - Correct initialization of the scheduler.
 *  - Smooth transition to user-level execution.
 *
 *****************************************************************************/

#include "../h/const.h"
#include "../h/types.h"
#include "../h/pcb.h"
#include "../h/asl.h"
#include "../h/scheduler.h"
#include "../h/exceptions.h"
#include "../h/interrupts.h"
#include "/usr/include/umps3/umps/libumps.h"


/* External function prototypes */
extern void test(void);           /* First user process */
extern void uTLB_RefillHandler(void); /* TLB refill exception handler */

/* Global System Variables */
pcb_PTR readyQueue;             /* Head of the ready queue */
pcb_PTR currentProcess;         /* Currently executing process */
int processCount;               /* Total active processes */
int softBlockedCount;           /* Processes blocked on device I/O */
int devSemaphore[DEVSEM_COUNT]; /* Array of device semaphores */
cpu_t startTOD;                 /* Start time of the current process */
state_PTR exceptState;          /* Pointer to exception state */

/***************************************************************
 *  exceptionHandler - Handles Exceptions
 *
 *  This function is responsible for handling exceptions by 
 *  determining the type of exception and calling the appropriate 
 *  exception handler.
 *
 *  - Interrupts are handled via `handleInterrupt`.
 *  - TLB exceptions are handled via `handleTLB`.
 *  - System calls are handled via `handleSyscall`.
 *  - Other exceptions trigger a program trap (`handleProgramTrap`).
 *
 *  This function is critical to maintaining system stability 
 *  and ensuring proper execution of processes.
 * 
 *  Parameters:
 *    - None
 *
 *  Returns:
 *    - None (void)
 ***************************************************************/
HIDDEN void exceptionHandler() {
    int exCode;
    
    exceptState = (state_PTR) BIOSDATAPAGE; /* Get exception state from BIOS Data Page */
    exCode = (exceptState->s_cause & GETEXECCODE) >> CAUSESHIFT;    /* Extract exception type */

    switch(exCode) {
        case INTERRUPT:
            handleInterrupt();  /* Handle external hardware interrupts */
            break;
        case TLBMOD:
        case TLBINVLOAD:
        case TLBINVSTORE:
            handleTLB();    /* Handle memory access issues */
            break;
        case SYSCALLEX:
            handleSyscall();    /* Handle system calls */
            break;
        default:
            handleProgramTrap();    /* Handle unexpected exceptions */
            break;
    }
}


/***************************************************************
 *  main - System Initialization & First Process Creation
 *
 *  This function initializes the system by:
 *
 *  - Setting up exception vectors.
 *  - Initializing process control blocks and active semaphores.
 *  - Creating the first user process (`test`).
 *  - Starting the process scheduler.
 *
 *  If process creation fails, the system enters a panic state.
 * 
 *  This is the entry point for the operating system.
 *
 *  Parameters:
 *    - None
 *
 *  Returns:
 *    - `int` (should never return, as the scheduler takes over).
 ***************************************************************/
int main() {
    pcb_PTR firstProcess;         /* Pointer to the first process */
    passupvector_t *passUpVector; /* Structure for exception handling */
    devregarea_t *deviceRegArea;  /* Holds system device register info */
    memaddr ramTop;               /* Holds the top address of RAM */
    int i;

    /* Retrieve system memory and device information */
    passUpVector = (passupvector_t *) PASSUPVECTOR;
    deviceRegArea = (devregarea_t *) RAMBASEADDR;
    ramTop = deviceRegArea->rambase + deviceRegArea->ramsize;

    /* Setup exception handler vectors */
    passUpVector->tlb_refill_handler = (memaddr) uTLB_RefillHandler;
    passUpVector->tlb_refill_stackPtr = NUCLEUSSTACK;
    passUpVector->exception_handler = (memaddr) exceptionHandler;
    passUpVector->exception_stackPtr = NUCLEUSSTACK;

    /* Initialize system data structures */
    initPcbs(); /* Initialize the PCB free list */
    initASL();  /* Initialize the Active Semaphore List */

    /* Initialize system state */
    processCount = 0;
    softBlockedCount = 0;
    readyQueue = mkEmptyProcQ();    /* Create an empty ready queue */
    currentProcess = NULL;  /* No process is currently running */

    /* Initialize all device semaphores to 0 */
    for (i = 0; i < DEVSEM_COUNT; i++) {
        devSemaphore[i] = 0;
    }

    /* Set the interval timer to generate periodic clock interrupts */
    LDIT(PANDOS_CLOCKINTERVAL);

    /* Allocate the first process */
    firstProcess = allocPcb();
    if (firstProcess == NULL) {
        PANIC();    /* No PCBs available, critical failure */
    }
    
    /* Initialize processor state for first process */
    firstProcess->p_s.s_status = ALLOFF | STATUS_IEp | STATUS_IM | STATUS_TE | STATUS_CU0;
    firstProcess->p_s.s_sp = ramTop;         /* Set stack pointer to top of RAM */
    firstProcess->p_s.s_pc = (memaddr) test; /* Set program counter to `test` */
    firstProcess->p_s.s_t9 = (memaddr) test; /* Set T9 register for function call */
    
    /* Initialize process control block fields */
    firstProcess->p_time = 0;   /* Initialize execution time */
    firstProcess->p_semAdd = NULL;
    firstProcess->p_supportStruct = NULL;

    /* Add process to system */
    insertProcQ(&readyQueue, firstProcess);
    processCount++; /* Increase process count */

    /* Start the scheduler, which will execute the first process */
    schedule();
    
    /* This should never be reached */
    return 0;
}