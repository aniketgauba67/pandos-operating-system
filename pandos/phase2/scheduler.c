/******************************* scheduler.c **********************************
 *
 *  Module: Process Scheduling
 *
 *  This module is responsible for selecting and running processes, 
 *  ensuring fair scheduling, and handling system idle states.
 *
 *  The module provides:
 *  
 *  - `schedule`   : Selects the next process to run or handles system idle.
 *  - `runProcess` : Restores the state of a given process and executes it.
 *
 *  Data Structures Used:
 *
 *  - `readyQueue`      : Queue of processes ready for execution.
 *  - `currentProcess`  : Pointer to the currently executing process.
 *  - `processCount`    : Total number of active processes.
 *  - `softBlockedCount`: Number of processes waiting for device I/O.
 *
 *  Policies Followed:
 *
 *  - **Process Selection Policy:**  
 *    - The next process is selected in **FIFO (First-In-First-Out) order**.  
 *    
 *  - **Idle System Handling:**  
 *    - If no processes are ready, the system enters a **wait state**.  
 *    - If all processes are blocked on I/O, the system **waits for an interrupt**.  
 *    - If no process exists, the system **halts**.  
 *    - If a deadlock is detected (no ready processes but nonzero process count),  
 *      the system **panics**.  
 *
 *  This module ensures:
 *
 *  - Fair scheduling of processes.
 *  - Proper process switching and execution.
 *  - System stability in case of no ready processes.
 *
 *****************************************************************************/

#include "../h/asl.h"
#include "../h/types.h"
#include "../h/const.h"
#include "../h/pcb.h"
#include "../h/scheduler.h"
#include "../h/interrupts.h"
#include "../h/initial.h"
#include "/usr/include/umps3/umps/libumps.h"

/***************************************************************
 *  runProcess - Restores and Runs a Given Process
 *
 *  This function restores the state of the given process (`proc`) 
 *  and transfers control to it for execution.
 *
 *  - Updates `currentProcess` to the given process.
 *  - Stores the current time to track CPU usage.
 *  - Loads the process state and resumes execution.
 *
 *  Parameters:
 *    - proc: Pointer to the process to be executed.
 *
 *  Returns:
 *    - None (void) - Transfers control to the process (no return).
 ***************************************************************/
void runProcess(pcb_PTR proc) {
    /* Update the global variable to point to the new process */
    currentProcess = proc;

    /* Record the time this process starts executing */
    STCK(startTOD);

    /* Load the process's saved state and begin execution */
    LDST(&(proc->p_s));
}


/***************************************************************
 *  schedule - Selects and Runs the Next Process
 *
 *  This function selects the next process from the `readyQueue` 
 *  and executes it. If no process is ready, it handles the 
 *  system state accordingly:
 *
 *  - If no processes exist, the system halts.
 *  - If all processes are blocked on I/O, the system waits.
 *  - If deadlock occurs (no ready/running processes), the system panics.
 *
 *  Parameters:
 *    - None
 *
 *  Returns:
 *    - None (void) - Transfers control to the selected process (no return).
 ***************************************************************/
void schedule() {
    /* Retrieve the next process from the ready queue */
    currentProcess = removeProcQ(&readyQueue);
    
    if (currentProcess != NULL) {
        /* A process is available, set its time slice and execute it */
        setTIMER(INITIALPLT);
        runProcess(currentProcess);
    }

    /* No processes to run */
    if (processCount == 0) {
        HALT(); /* System shutdown (no return) */
    }

    /* Processes exist but are blocked waiting for I/O */
    if (softBlockedCount > 0) {
        /* Enable interrupts and enter wait state until an interrupt occurs */
        setSTATUS(ALLOFF | STATUS_IM | STATUS_IEc); /* Enable interrupts */
        setTIMER(NEVER); /* Disable local timer */
        WAIT(); /* Enter wait state until an interrupt occurs */
    }

    /* Deadlock detected - no running or ready processes but there are
       processes that are not blocked on I/O */
    PANIC();
}