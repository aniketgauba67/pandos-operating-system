/******************************* interrupts.c *********************************
 *
 *  Module: Interrupt Handling
 *
 *  This module handles hardware-generated interrupts, including:
 *  
 *  - **Processor Local Timer Interrupt** (Process time slice expiration).
 *  - **Interval Timer Interrupt** (Clock tick for pseudo-clock).
 *  - **Device Interrupts** (External devices on interrupt lines 3-7).
 *
 *  The module provides:
 *  
 *  - `handleInterrupt`         : Main interrupt handler.
 *  - `handleTimerInterrupt`    : Handles process time slice expiration.
 *  - `handleClockInterrupt`    : Handles system clock ticks.
 *  - `handleDeviceInterrupt`   : Handles device interrupts.
 *  - `findInterruptedDevice`   : Identifies which device caused an interrupt.
 *
 *  Data Structures Used:
 *
 *  - `devSemaphore[]` : Array of semaphores for device synchronization.
 *  - `readyQueue`     : Queue of processes ready for execution.
 *  - `currentProcess` : Pointer to the currently executing process.
 *  - `interruptTime`  : Time recorded at the moment of the interrupt.
 *  - `remainingTime`  : Remaining time slice before the interrupt occurred.
 * 
 *  Policies Followed:
 *
 *  - **Interrupt Prioritization:**  
 *    - PLT interrupts (Line 1) have the highest priority.  
 *    - System-wide clock (Line 2) is next.  
 *    - Device I/O interrupts (Lines 3-7) have the lowest priority and are handled 
 *      in order from Line 3 to Line 7.  
 *    
 *  - **Time Accounting:**  
 *    - I/O interrupt handling time is charged to the process that initiated I/O.  
 *    - PLT interrupt handling time is charged to the **current process**.  
 *    - System-wide Interval Timer interrupt handling time is **not charged** to 
 *      any process, since it is a global event.  
 *    
 *  - **Process Unblocking:**  
 *    - If a process is waiting for an I/O device, it is unblocked and placed in 
 *      the Ready Queue.  
 *    - If no process was waiting for an I/O device, the interrupt is acknowledged, 
 *      and execution resumes normally.  
 *    
 *  - **Preemption and Rescheduling:**  
 *    - If the interrupt occurs during a process’s execution, the CPU state is saved,  
 *      and control returns to the Scheduler.  
 *
 *  This module ensures:
 *
 *  - Efficient handling of interrupts with minimal overhead.
 *  - Proper synchronization between hardware and processes.
 *  - Correct scheduling decisions based on interrupted processes.
 *
 *****************************************************************************/

#include "../h/asl.h"
#include "../h/types.h"
#include "../h/const.h"
#include "../h/pcb.h"
#include "../h/scheduler.h"
#include "../h/interrupts.h"
#include "../h/exceptions.h"
#include "../h/initial.h"
#include "/usr/include/umps3/umps/libumps.h"

extern state_PTR exceptState;   /* Pointer to the exception state */


/* Helper Function Prototypes */
HIDDEN int findInterruptedDevice(int lineNumber);
HIDDEN void handleDeviceInterrupt(int lineNumber);
HIDDEN void handleTimerInterrupt(void);
HIDDEN void handleClockInterrupt(void);

/* Global Variables */
cpu_t interruptTime;  /* Time recorded when interrupt occurs */
cpu_t remainingTime;  /* Remaining time slice before the interrupt */

/***************************************************************
 *  findInterruptedDevice - Identifies the Device Causing the Interrupt
 *
 *  This function checks the interrupting devices on the given line 
 *  and returns the device number that triggered the interrupt.
 *
 *  Parameters:
 *    - lineNumber: The interrupt line number (3-7).
 *
 *  Returns:
 *    - The device number (0-7) that triggered the interrupt.
 ***************************************************************/
HIDDEN int findInterruptedDevice(int lineNumber) {
    devregarea_t *devReg;
    unsigned int bitMap;
    
    devReg = (devregarea_t *) RAMBASEADDR; 
    bitMap = devReg->interrupt_dev[lineNumber - OFFSET];
    
    /* Check which device caused the interrupt (from highest to lowest priority) */
    if (bitMap & DEV0INT) return DEV0;
    if (bitMap & DEV1INT) return DEV1;
    if (bitMap & DEV2INT) return DEV2;
    if (bitMap & DEV3INT) return DEV3;
    if (bitMap & DEV4INT) return DEV4;
    if (bitMap & DEV5INT) return DEV5;
    if (bitMap & DEV6INT) return DEV6;
    return DEV7;     /* Default to the last device */
}

/***************************************************************
 *  handleInterrupt - Main Interrupt Handler
 *
 *  This function determines the type of interrupt that occurred 
 *  and calls the corresponding handler.
 *
 *  Parameters:
 *    - None
 *
 *  Returns:
 *    - None (void)
 ***************************************************************/
void handleInterrupt(void) {
    int lineNumber;
    unsigned int cause;
    
    /* Save the current time and remaining process time slice */
    STCK(interruptTime);
    remainingTime = getTIMER();
    exceptState = (state_PTR) BIOSDATAPAGE;
    
    /* Extract the cause register value to identify the interrupt type */
    cause = exceptState->s_cause;
    
    if (cause & LINE1INT) { 
        handleTimerInterrupt(); /* PLT interrupt (process preemption) */
    } else if (cause & LINE2INT) { 
        handleClockInterrupt(); /* Interval timer interrupt (pseudo-clock) */
    } else {
        /* Determine which I/O device interrupt line was activated (3-7) */
        if (cause & LINE3INT) {
            lineNumber = LINE3;
        } else if (cause & LINE4INT) {
            lineNumber = LINE4; 
        } else if (cause & LINE5INT) {
            lineNumber = LINE5;
        } else if (cause & LINE6INT) {
            lineNumber = LINE6;
        } else {
            lineNumber = LINE7;
        }
        
        handleDeviceInterrupt(lineNumber); 
    }
}

/***************************************************************
 *  handleDeviceInterrupt - Handles Device Interrupts (Lines 3-7)
 *
 *  This function processes interrupts from external devices by:
 *  
 *  - Identifying the device causing the interrupt.
 *  - Acknowledging the interrupt.
 *  - Unblocking any processes waiting on the device.
 *
 *  Parameters:
 *    - lineNumber: The interrupt line number (3-7).
 *
 *  Returns:
 *    - None (void)
 ***************************************************************/
HIDDEN void handleDeviceInterrupt(int lineNumber) {
    int devNum, semIndex, statusCode, isTermTransmit; 
    pcb_PTR unblockedProc;
    devregarea_t *devRegs;
    cpu_t currentTime;
    
    /* Get pointer to the device register area */
    devRegs = (devregarea_t *) RAMBASEADDR;
    
    /* Identify the specific device that triggered the interrupt */
    devNum = findInterruptedDevice(lineNumber);

    /* Calculate the semaphore index based on the interrupt line and device number */
    semIndex = ((lineNumber - OFFSET) * DEVPERINT) + devNum;
    
    /* Initialize transmission flag to false */
    isTermTransmit = FALSE;
    
    /* Special handling for terminal devices (they have separate receive/transmit sub-devices) */
    if (lineNumber == LINE7) {
        /* Check if the transmission sub-device triggered the interrupt */
        isTermTransmit = ((devRegs->devreg[semIndex].t_transm_status) & STATUSON) != READY;
        
        if (isTermTransmit) {
            /* Transmission interrupt: retrieve status and acknowledge */
            statusCode = devRegs->devreg[semIndex].t_transm_status;
            devRegs->devreg[semIndex].t_transm_command = ACK;
            
            /* Unblock the process waiting for transmission completion */
            unblockedProc = removeBlocked(&devSemaphore[semIndex + DEVPERINT]);
            devSemaphore[semIndex + DEVPERINT]++; 
        } else {
            /* Reception interrupt: retrieve status and acknowledge */
            statusCode = devRegs->devreg[semIndex].t_recv_status;
            devRegs->devreg[semIndex].t_recv_command = ACK;
            
            /* Unblock the process waiting for data reception */
            unblockedProc = removeBlocked(&devSemaphore[semIndex]);
            devSemaphore[semIndex]++;
        }
    } else {
        /* Regular (non-terminal) device interrupt */

        /* Retrieve the device status and acknowledge the interrupt */
        statusCode = devRegs->devreg[semIndex].d_status;
        devRegs->devreg[semIndex].d_command = ACK;
        
        /* Unblock the process waiting for this device */
        unblockedProc = removeBlocked(&devSemaphore[semIndex]);
        devSemaphore[semIndex]++;
    }
    
    /* If no process was blocked on this device, resume the current process */
    if (unblockedProc == NULL) {
        if (currentProcess != NULL) {
            /* Save the state of the currently running process */
            saveCurrentState();
            
            /* Update CPU time for the current process */
            currentProcess->p_time += (interruptTime - startTOD);
            
            /* Resume execution of the current process with the remaining time slice */
            setTIMER(remainingTime);
            runProcess(currentProcess);
        }

        /* No process is waiting, so schedule the next available process */
        schedule();
        return; /* Unreachable, but ensures clarity */
    }

    /* A process was waiting for this device: unblock it */

    /* Store the device status code in the process's return register */
    unblockedProc->p_s.s_v0 = statusCode;

    /* Move the process from the blocked state to the ready queue */
    insertProcQ(&readyQueue, unblockedProc);

    /* Reduce the count of soft-blocked processes */
    softBlockedCount--; 
    
    /* If a process is currently executing, update its state and resume execution */
    if (currentProcess != NULL) { 
        saveCurrentState();
        setTIMER(remainingTime);
        
        /* Update CPU time accounting for the current and unblocked processes */
        currentProcess->p_time += (interruptTime - startTOD);
        
        /* Get the current time to update the unblocked process's CPU time */
        STCK(currentTime);
        unblockedProc->p_time += (currentTime - interruptTime);
        
        /* Resume execution of the current process */
        runProcess(currentProcess);
    }
    
     /* No process is currently running, so call the scheduler */
    schedule();
}

/***************************************************************
 *  handleTimerInterrupt - Handles Processor Local Timer Interrupt
 *
 *  This function is triggered when a process's time slice expires. 
 *  The current process is moved back to the ready queue, and the 
 *  scheduler selects the next process to execute.
 *
 *  Parameters:
 *    - None
 *
 *  Returns:
 *    - None (void)
 ***************************************************************/
HIDDEN void handleTimerInterrupt(void) {
    cpu_t currentTime;
    
    /* Only handle the interrupt if there is a running process */
    if (currentProcess != NULL) {
        setTIMER(NEVER);    /* Prevent immediate re-triggering of the PLT */
        
        /* Save the current process state */
        saveCurrentState();
        STCK(currentTime);
        currentProcess->p_time += (currentTime - startTOD); /* Update CPU time */
        
        /* Move the process back to the Ready Queue */
        insertProcQ(&readyQueue, currentProcess);
        currentProcess = NULL;
        
        /* Select the next process */
        schedule();
    }
    
    /* Should never get here if no current process */
    PANIC();
}

/***************************************************************
 *  handleClockInterrupt - Handles Interval Timer Interrupt (Clock Tick)
 *
 *  This function is called every clock tick to wake up processes 
 *  waiting on the pseudo-clock semaphore.
 *
 *  Parameters:
 *    - None
 *
 *  Returns:
 *    - None (void)
 ***************************************************************/
HIDDEN void handleClockInterrupt(void) {
    pcb_PTR blockedProc;
    
    /* Reset the interval timer for the next tick */
    LDIT(PANDOS_CLOCKINTERVAL);
    
    /* Unblock all processes waiting on the pseudo-clock */
    while (headBlocked(&devSemaphore[PSEUDOCLOCK_SEM]) != NULL) { 
        blockedProc = removeBlocked(&devSemaphore[PSEUDOCLOCK_SEM]);
        insertProcQ(&readyQueue, blockedProc);
        softBlockedCount--; 
    }
    
    /* Reset the pseudo-clock semaphore to 0 */
    devSemaphore[PSEUDOCLOCK_SEM] = 0;
    
    /* Resume execution of the current process if it exists */
    if (currentProcess != NULL) { 
        setTIMER(remainingTime);
        saveCurrentState();
        currentProcess->p_time += (interruptTime - startTOD);
        runProcess(currentProcess);
    }
    
    /* If no process is running, pick the next one */
    schedule();
}

