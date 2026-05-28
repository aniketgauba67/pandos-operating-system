/******************************* exception.c *********************************
 *
 *  Module: Exception Handling
 *
 *  This module handles exceptions, including system calls, program traps, 
 *  and TLB (Translation Lookaside Buffer) exceptions. It also manages 
 *  process control operations such as blocking, terminating, and handling 
 *  synchronization through semaphores.
 *
 *  This module provides:
 *  
 *  - System Call Handling (`handleSyscall`)
 *  - Exception Handling (`handleProgramTrap`, `handleTLB`, `passUpOrDie`)
 *  - Process Control (`blockProcess`, `createProcess`, `terminateProcess`)
 *  - Synchronization Operations (`passerenOp`, `verhogenOp`)
 *  - Device I/O Handling (`waitForDevice`)
 *
 *  Policies Followed:
 *
 *  - **Exception Handling Policy:**  
 *    - If an exception can be handled **locally**, the kernel does so.  
 *    - If a process has a support structure, the exception is **passed up**.  
 *    - If no support structure is available, the process is **terminated**.  
 *    
 *  - **System Call Policy:**  
 *    - System calls are only valid in **kernel mode**.  
 *    - If a syscall is invalid or from user mode, it triggers a **program trap**.  
 *    
 *  This module ensures:
 *
 *  - Proper handling of exceptions and system calls.
 *  - Safe synchronization of processes and resources.
 *  - Correct process termination if exceptions are unhandled.
 *
 *****************************************************************************/

#include "../h/asl.h"
#include "../h/types.h"
#include "../h/const.h"
#include "../h/pcb.h"
#include "../h/scheduler.h"
#include "../h/exceptions.h"
#include "../h/interrupts.h"
#include "../h/initial.h"
#include "/usr/include/umps3/umps/libumps.h"

extern state_PTR exceptState; /* Pointer to the current exception state */

/* ============================== */
/* Helper Function Prototypes     */
/* ============================== */
HIDDEN void blockProcess(int *semAddr);
HIDDEN void createProcess(state_PTR stateSys, support_t *supportPtr);
HIDDEN void terminateProcess(pcb_PTR proc);
HIDDEN void passerenOp(int *semAddr);
HIDDEN void verhogenOp(int *semAddr);
HIDDEN void waitForDevice(int lineNum, int devNum, int isReadOperation);
HIDDEN void getCpuTime();
HIDDEN void waitForClock();
HIDDEN void getSupportPointer();

/***************************************************************
 *  copyState - Copies a State from Source to Destination
 *
 *  This function copies all register values from `source` 
 *  to `dest`, including general-purpose registers and special 
 *  registers like `s_entryHI`, `s_cause`, `s_status`, and `s_pc`.
 *
 *  Parameters:
 *    - source: Pointer to the source state.
 *    - dest: Pointer to the destination state.
 ***************************************************************/
void copyState(state_PTR source, state_PTR dest) {
    int i;
    dest->s_entryHI = source->s_entryHI;
    dest->s_cause = source->s_cause;
    dest->s_status = source->s_status;
    dest->s_pc = source->s_pc;

    /* Copy all general-purpose registers */
    for (i = 0; i < STATEREGNUM; i++) {
        dest->s_reg[i] = source->s_reg[i];
    }
}

/***************************************************************
 *  saveCurrentState - Updates Current Process State
 *
 *  This function saves the current exception state into the 
 *  process control block (`currentProcess->p_s`).
 *
 *  Parameters:
 *    - None
 ***************************************************************/
void saveCurrentState() {
    copyState(exceptState, &(currentProcess->p_s));
}

/***************************************************************
 *  blockProcess - Blocks a Process on a Semaphore
 *
 *  This function blocks the current process on the given semaphore 
 *  (`semAddr`). The process is removed from execution and added 
 *  to the semaphore queue.
 *
 *  Parameters:
 *    - semAddr: Pointer to the semaphore.
 ***************************************************************/
HIDDEN void blockProcess(int *semAddr) {
    cpu_t currentTime;

    /* Update process execution time before blocking */
    STCK(currentTime);
    currentProcess->p_time += (currentTime - startTOD);

    /* Insert process into the semaphore's queue */
    insertBlocked(semAddr, currentProcess);

    /* Remove process from execution */
    currentProcess = NULL;
}

/***************************************************************
 *  createProcess - Creates a New Process
 *
 *  This function allocates a new PCB, initializes it with the 
 *  given state, and inserts it into the ready queue and process 
 *  tree. If allocation fails, it returns an error code.
 *
 *  Parameters:
 *    - stateSys: Pointer to the initial state of the new process.
 *    - supportPtr: Pointer to the support structure.
 ***************************************************************/
HIDDEN void createProcess(state_PTR stateSys, support_t *supportPtr) {
    cpu_t currentTime;
    pcb_PTR newProc;
    
    /* Allocate PCB for new process */
    newProc = allocPcb();
    
    if (newProc != NULL) {
        /* Initialize new process state */
        copyState(stateSys, &(newProc->p_s));
        newProc->p_supportStruct = supportPtr;
        newProc->p_time = 0;
        newProc->p_semAdd = NULL;

        /* Insert into system process structures */
        insertProcQ(&readyQueue, newProc);
        insertChild(currentProcess, newProc);
        processCount++;
        
        /* Success: return 0 in v0 register */
        currentProcess->p_s.s_v0 = 0;
    } else {
        /* Failure: return -1 in v0 register */
        currentProcess->p_s.s_v0 = -1;
    }

    /* Update current process execution time */
    STCK(currentTime);
    currentProcess->p_time += (currentTime - startTOD);
    
    /* Resume execution */
    runProcess(currentProcess);
}

/***************************************************************
 *  terminateProcess - Terminates a Process and its Children
 *
 *  This function recursively terminates a process and its 
 *  child processes. It also handles removing the process 
 *  from the appropriate queue or semaphore.
 *
 *  Parameters:
 *    - proc: Pointer to the process control block to terminate.
 ***************************************************************/
HIDDEN void terminateProcess(pcb_PTR proc) {
    int *semAddr;
    int isDevSem;
    
    /* Recursively terminate child processes */
    while (!emptyChild(proc)) {
        terminateProcess(removeChild(proc));
    }

    /* Identify the semaphore this process is blocked on (if any) */
    semAddr = proc->p_semAdd;

    if (proc == currentProcess) {
        outChild(proc);
    } 
    else if (semAddr != NULL) {
        outBlocked(proc);
        isDevSem = (semAddr >= &devSemaphore[0] && 
                    semAddr <= &devSemaphore[DEVSEM_COUNT-1]);

        /* Adjust semaphore count if it is not a device semaphore */
        if (!isDevSem) {
            (*semAddr)++;
        } else {
            softBlockedCount--;
        }
    } else {
        outProcQ(&readyQueue, proc);
    }

    /* Free PCB and reduce process count */
    freePcb(proc);
    processCount--;
}

/***************************************************************
 *  passerenOp - Performs the P (Wait) Operation on a Semaphore
 *
 *  This function decrements the given semaphore (`semAddr`). If the 
 *  resulting value is negative, the current process is blocked on 
 *  the semaphore and removed from execution.
 *
 *  - If `semAddr` becomes negative, the process is blocked.
 *  - Otherwise, the process continues execution.
 *
 *  Parameters:
 *    - semAddr: Pointer to the semaphore to decrement.
 ***************************************************************/
HIDDEN void passerenOp(int *semAddr) {
    cpu_t currentTime;
    
    (*semAddr)--;   /* Decrement the semaphore */
    
    /* If the semaphore is negative, block the process */
    if ((*semAddr) < 0) {
        blockProcess(semAddr);
        schedule();
    }

    /* Update CPU time before resuming execution */
    STCK(currentTime);
    currentProcess->p_time += (currentTime - startTOD);
    runProcess(currentProcess);
}

/***************************************************************
 *  verhogenOp - Performs the V (Signal) Operation on a Semaphore
 *
 *  This function increments the given semaphore (`semAddr`). If the 
 *  resulting value is non-positive, a blocked process (if any) is 
 *  removed from the semaphore queue and made ready.
 *
 *  - If `semAddr` is <= 0, a waiting process is unblocked.
 *  - Otherwise, the semaphore count is simply increased.
 *
 *  Parameters:
 *    - semAddr: Pointer to the semaphore to increment.
 ***************************************************************/
HIDDEN void verhogenOp(int *semAddr) {
    cpu_t currentTime;
    pcb_PTR unblocked;
    
    (*semAddr)++;   /* Increment the semaphore */
    
    /* If a process is waiting, unblock it */
    if ((*semAddr) <= 0) {
        unblocked = removeBlocked(semAddr);
        if (unblocked != NULL) {
            insertProcQ(&readyQueue, unblocked);
        }
    }

    /* Update CPU time before resuming execution */
    STCK(currentTime);
    currentProcess->p_time += (currentTime - startTOD);
    runProcess(currentProcess);
}

/***************************************************************
 *  waitForDevice - Waits for a Device to Complete an Operation
 *
 *  This function blocks the current process until an I/O device 
 *  (identified by `lineNum` and `devNum`) completes an operation.
 *  
 *  - If the device is a terminal, it distinguishes between read 
 *    and write operations.
 *  - The process is added to the appropriate device semaphore queue.
 *  - Execution resumes when the I/O operation completes.
 *
 *  Parameters:
 *    - lineNum        : The interrupt line number of the device.
 *    - devNum         : The device number on the line.
 *    - isReadOperation: Boolean flag (1 for read, 0 for write).
 ***************************************************************/
HIDDEN void waitForDevice(int lineNum, int devNum, int isReadOperation) {
    int semIndex;
    
    /* Calculate terminal device semaphore index */
    if (lineNum == TERMINT) {
        semIndex = DEV_SEM_INDEX(lineNum, devNum);
        if (!isReadOperation) {
            semIndex += DEVPERINT;
        }
    } else {
        semIndex = DEV_SEM_INDEX(lineNum, devNum);
    }

    /* Increment blocked count and block the process */
    softBlockedCount++;
    devSemaphore[semIndex]--;
    blockProcess(&devSemaphore[semIndex]);
    schedule();
}

/***************************************************************
 *  getCpuTime - Gets CPU Time Used by the Current Process
 *
 *  This function calculates the total CPU time used by the 
 *  current process by adding the previously recorded time 
 *  with the current time difference.
 *
 *  - The result is stored in the `s_v0` register.
 *  - The process continues execution after retrieving the time.
 *
 *  Parameters:
 *    - None
 ***************************************************************/
HIDDEN void getCpuTime() {
    cpu_t currentTime;
    
    /* Get current time */
    STCK(currentTime);

    /* Calculate total CPU time used by the process */
    currentProcess->p_s.s_v0 = currentProcess->p_time + (currentTime - startTOD);
    currentProcess->p_time += (currentTime - startTOD);
    
    runProcess(currentProcess);
}

/***************************************************************
 *  waitForClock - Blocks the Process Until the Next Clock Tick
 *
 *  This function decrements the pseudo-clock semaphore and blocks 
 *  the current process until the next clock interrupt occurs.
 *
 *  - The process is added to the pseudo-clock queue.
 *  - Execution resumes when the clock interrupt unblocks the process.
 *
 *  Parameters:
 *    - None
 ***************************************************************/
HIDDEN void waitForClock() {
    devSemaphore[PSEUDOCLOCK_SEM]--;    /* Decrement the pseudo-clock semaphore */

    /* Block the process until the next clock interrupt */
    blockProcess(&devSemaphore[PSEUDOCLOCK_SEM]);
    softBlockedCount++;
    schedule();
}

/***************************************************************
 *  getSupportPointer - Returns the Support Structure Pointer
 *
 *  This function retrieves the support structure pointer for the 
 *  current process and stores it in the `s_v0` register.
 *
 *  - If a support structure exists, its address is returned.
 *  - If no support structure is present, NULL is returned.
 *
 *  Parameters:
 *    - None
 ***************************************************************/
HIDDEN void getSupportPointer() {
    cpu_t currentTime;
    
    /* Store the support structure pointer (or NULL) in s_v0 */
    currentProcess->p_s.s_v0 = (int) currentProcess->p_supportStruct;
    
    /* Update the process's CPU time */
    STCK(currentTime);
    currentProcess->p_time += (currentTime - startTOD);

    /* Resume execution of the current process */
    runProcess(currentProcess);
}

/***************************************************************
 *  passUpOrDie - Handles Exceptions via "Pass Up or Die" Policy
 *
 *  This function follows the "Pass Up or Die" policy for handling 
 *  exceptions. If the current process has a support structure, the 
 *  exception is passed to the support-level handler. If no support 
 *  structure exists, the process is terminated.
 *
 *  Behavior:
 *  - If a support structure exists:
 *    1. The exception state is copied into the appropriate support 
 *       structure entry (`sup_exceptState[exceptionType]`).
 *    2. The process's accumulated CPU time is updated.
 *    3. Control is transferred to the support-level exception handler 
 *       via `LDCXT`, which loads the support-level execution context.
 *
 *  - If no support structure exists:
 *    1. The process and all its children are recursively terminated.
 *    2. The process is removed from execution.
 *    3. The scheduler is invoked to select the next process.
 *
 *  Parameters:
 *    - exceptionType: Specifies the type of exception (General or TLB).
 *
 *  This function does not return, as control is either passed to the 
 *  support level or the process is terminated.
 ***************************************************************/
void passUpOrDie(int exceptionType) {
    cpu_t currentTime;
    
    /* Check if the current process has a support structure */
    if (currentProcess->p_supportStruct != NULL) {
        /* Copy the exception state into the corresponding support structure */
        copyState(exceptState, 
                &(currentProcess->p_supportStruct->sup_exceptState[exceptionType]));

        /* Update the process's CPU time */
        STCK(currentTime);
        currentProcess->p_time += (currentTime - startTOD);
        
        /* Transfer control to the support-level exception handler */
        LDCXT(
            currentProcess->p_supportStruct->sup_exceptContext[exceptionType].c_stackPtr,
            currentProcess->p_supportStruct->sup_exceptContext[exceptionType].c_status,
            currentProcess->p_supportStruct->sup_exceptContext[exceptionType].c_pc
        );
    }

    /* If no support structure exists, terminate the process */
    terminateProcess(currentProcess);
    currentProcess = NULL;

    /* Schedule the next process */
    schedule();
}

/***************************************************************
 *  handleSyscall - Handles System Calls
 *
 *  This function processes system calls (e.g., create process, 
 *  terminate process, I/O operations). If a syscall is invalid 
 *  or from user mode, it triggers a program trap.
 *
 *  Parameters:
 *    - None
 ***************************************************************/
void handleSyscall() {
    int syscallCode;
    int isUserMode;
    int isValidSyscall;
    
    exceptState = (state_PTR) BIOSDATAPAGE;
    syscallCode = exceptState->s_a0;
    
    /* Advance PC to prevent re-execution of syscall */
    exceptState->s_pc += WORDLEN;
    
    isUserMode = (exceptState->s_status & STATUS_KUp) != ALLOFF;
    
    if (isUserMode) {
        exceptState->s_cause = (exceptState->s_cause & RESINSTRCODE);
        handleProgramTrap();    /* Syscall from user mode is illegal */
        return;
    }
    
    isValidSyscall = (syscallCode >= CREATEPROCESS && syscallCode <= GETSUPPORTPTR);
    
    if (!isValidSyscall) {
        passUpOrDie(GENERALEXCEPT);
        return;
    }
    
    saveCurrentState();
    
    /* Handle valid syscalls */
    switch (syscallCode) {
        case CREATEPROCESS:
            createProcess(
                (state_PTR) currentProcess->p_s.s_a1,
                (support_t *) currentProcess->p_s.s_a2
            );
            break;
            
        case TERMINATEPROCESS:
            terminateProcess(currentProcess);
            currentProcess = NULL;
            schedule();
            break;
            
        case PASSEREN:
            passerenOp((int *) currentProcess->p_s.s_a1);
            break;
            
        case VERHOGEN:
            verhogenOp((int *) currentProcess->p_s.s_a1);
            break;
            
        case WAITIO:
            waitForDevice(
                currentProcess->p_s.s_a1, 
                currentProcess->p_s.s_a2, 
                currentProcess->p_s.s_a3
            );
            break;
            
        case GETCPUTIME:
            getCpuTime();
            break;
            
        case WAITCLOCK:
            waitForClock();
            break;
            
        case GETSUPPORTPTR:
            getSupportPointer();
            break;
            
        default:
            passUpOrDie(GENERALEXCEPT);
            break;
    }
}

/***************************************************************
 *  handleProgramTrap - Handles Program Traps
 *
 *  This function is triggered when a program trap occurs. Program traps 
 *  typically arise from illegal instructions, invalid memory accesses, 
 *  or arithmetic exceptions (e.g., division by zero).
 *
 *  - If the process has a support structure, the exception is **passed up** 
 *    to the support-level handler using `passUpOrDie(GENERALEXCEPT)`.
 *  - If no support structure exists, the process is **terminated**.
 *
 *  Parameters:
 *    - None
 ***************************************************************/
void handleProgramTrap() {
    passUpOrDie(GENERALEXCEPT);
}

/***************************************************************
 *  handleTLB - Handles TLB Exceptions
 *
 *  This function is called when a **TLB (Translation Lookaside Buffer)** 
 *  exception occurs. These exceptions happen when a memory access 
 *  cannot be translated due to:
 *
 *  - **TLB Modification Exception:** Attempting to write to a read-only page.
 *  - **TLB Invalid Exception:** Accessing an unmapped virtual memory address.
 *
 *  - If the process has a support structure, the exception is **passed up** 
 *    using `passUp(PGFAULTEXCEPT)`, allowing the user-level handler to resolve it.
 *  - If no support structure exists, the process is **terminated**.
 *
 *  Parameters:
 *    - None
 ***************************************************************/
void handleTLB() {
    passUpOrDie(PGFAULTEXCEPT);
}
