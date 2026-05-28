/******************************* sysSupport.c ***************************************
 *
 *  Module: System Call and Device I/O Support
 *
 *  This module implements kernel-level support for user-level system calls
 *  and character I/O to terminals and printers. It provides:
 *
 *  - General exception dispatching (`generalExceptionHandler`)
 *  - System call handling (`syscallHandler`)
 *  - Program trap response (`programTrapHandler`)
 *  - Printer and terminal read/write operations
 *
 *  Data Structures Used:
 *
 *  - Support Structure: Each U-proc is assigned a `support_t` structure
 *    containing exception state and private memory information.
 *  - Device Registers: Memory-mapped device I/O registers used for
 *    communication with printers and terminals.
 *
 *  This module ensures:
 *
 *  - Secure and synchronized access to I/O devices using semaphores
 *  - Input validation for all system call arguments
 *  - Proper termination or continuation of U-procs based on exception type
 *
 *************************************************************************************/

#include "../h/sysSupport.h"

extern int devSems[]; /* Device semaphores array shared across modules */
extern int masterSem;   /* Semaphore for synchronizing with master process */

extern void delayHandler(void);

/***************************************************************
 *  isValidAddr - Validates a Memory Address in KUSEG
 *
 *  Ensures that the provided address lies within the
 *  user segment range (KUSEG).
 *
 *  Parameters:
 *    - addr: Pointer to user memory
 *
 *  Returns:
 *    - TRUE if address is valid, FALSE otherwise
 ***************************************************************/
HIDDEN int isValidAddr(void *addr) {
    unsigned int address;

    /* Cast to unsugned for comparison */
    address = (unsigned int)addr;

    /* Check if adddress fall in KUSEG region */
    return (address >= KUSEG && address < KSTACKPAGE);
}

/***************************************************************
 *  terminalOp - Performs Read or Write Operation on Terminal
 *
 *  Handles character-by-character transmission or reception
 *  on the terminal using memory-mapped registers.
 *
 *  Parameters:
 *    - isWrite: 1 for write, 0 for read
 *    - buffer : User buffer to read from or write to
 *    - length : Number of characters to write
 *
 *  Returns:
 *    - Number of characters processed, or negative error code
 ***************************************************************/
HIDDEN int terminalOp(int isWrite, char *buffer, int length) {
    unsigned int status;
    int i, deviceReg, done, termNo, semIndex;
    char ch;
 
    i = 0;
    done = FALSE;
    status = TERM_OK; /* Initalize terminal status */
    
    support_PTR supportStruct = (support_PTR)SYSCALL(GETSUPPORTPTR, 0, 0, 0);
    termNo = supportStruct->sup_asid - 1;   /* Terminal ID = ASID - 1 */
    
    deviceReg = DEV_REG_ADDR(TERMINT, termNo);  /* Get terminal device register */
    
    semIndex = DEV_SEM_INDEX(TERMINT, termNo);
    if (isWrite == FALSE) semIndex += DEVPERINT;    /* If reading, use reciever semaphore */
    
    /* Acquire terminal lock */
    SYSCALL(PASSEREN, (int)&devSems[semIndex], 0, 0);

    if (isWrite == TRUE) {
        /* Transmit characters one by one */
        while (i < length && (status & LOWBYTEMASK) == TERM_OK) {
            DISABLE_INTRPT;

            ((termreg_PTR)deviceReg)->transm_command = (buffer[i] << LOWEBYTESHIFT) | TERMCMD_CHAR;
            
            /* Wait for device to finish transmission */
            status = SYSCALL(WAITIO, TERMINT, termNo, 0);
            
            ENABLE_INTRPT;

            if ((status & LOWBYTEMASK) == TERM_OK) ++i;
        }
        
        /* Return num chars written or erro */
        status = ((status & LOWBYTEMASK) == TERM_OK) ? i : -(status & LOWBYTEMASK);

    } else {
        /* Read characters from terminal untill newline or error */
        while (done == FALSE) {
            DISABLE_INTRPT;

            /* Issue read command */
            ((termreg_PTR)deviceReg)->recv_command = TERMCMD_CHAR;

            /* Wait for completion */
            status = SYSCALL(WAITIO, TERMINT, termNo, 1);

            ENABLE_INTRPT;

            if ((status & LOWBYTEMASK) == TERM_OK) {
                /* Extract character */
                ch = (char)((status >> GETCHARSHIFT) & LOWBYTEMASK);
                buffer[i++] = ch;

                /* Stop on newline */
                if (ch == '\n') {
                    done = TRUE;
                }
            } else {
                /* Report error */
                status = -(status & LOWBYTEMASK);
                done = TRUE;
            }
        }
        
        /* Return num chars read */
        if ((status & LOWBYTEMASK) == TERM_OK) {
            status = i;
        }
    }
    
    /* Release device lock */
    SYSCALL(VERHOGEN, (int)&devSems[semIndex], 0, 0);
    
    return status;
}

/***************************************************************
 *  printerOp - Performs Write Operation on Printer
 *
 *  Sends a character buffer to the printer, one character
 *  at a time, using memory-mapped I/O.
 *
 *  Parameters:
 *    - buffer: Character buffer to print
 *    - length: Number of characters to print
 *
 *  Returns:
 *    - Number of characters printed, or negative error code
 ***************************************************************/
HIDDEN int printerOp(char *buffer, int length) {
    unsigned int status;
    int i, deviceReg;

    i = 0;
    status = PRIN_OK; /* Printer success status */
    
    support_PTR supportStruct = (support_PTR)SYSCALL(GETSUPPORTPTR, 0, 0, 0);
    int printerNo = supportStruct->sup_asid - 1;
    
    deviceReg = DEV_REG_ADDR(PRNTINT, printerNo);
    
    /* LOck printer */
    SYSCALL(PASSEREN, (int)&devSems[DEV_SEM_INDEX(PRNTINT, printerNo)], 0, 0);
            
    /* Write to the printer */
    while (i < length && (status & LOWBYTEMASK) == PRIN_OK) {
        ((device_PTR)deviceReg)->d_data0 = buffer[i];   /* Send character */
        DISABLE_INTRPT;
        ((device_PTR)deviceReg)->d_command = PRIN_CHAR;         /* Print command */
        status = SYSCALL(WAITIO, PRNTINT, printerNo, 0);    /* Wait for completion */
        ENABLE_INTRPT;

        if ((status & LOWBYTEMASK) == PRIN_OK) ++i;
    }
    
    /* Return written chars or error */
    status = ((status & LOWBYTEMASK) == PRIN_OK) ? i : -(status & LOWBYTEMASK);
    
    /* Unlock printer */
    SYSCALL(VERHOGEN, (int)&devSems[DEV_SEM_INDEX(PRNTINT, printerNo)], 0, 0);
    
    return status;
}

/***************************************************************
 *  generalExceptionHandler - Dispatches to Syscall or Trap
 *
 *  Inspects the cause code and delegates the exception to the
 *  appropriate handler (syscallHandler or programTrapHandler).
 ***************************************************************/
void generalExceptionHandler() {
    support_PTR supportStruct;
    unsigned int cause;
    
    supportStruct = (support_PTR)SYSCALL(GETSUPPORTPTR, 0, 0, 0);
    
    cause = supportStruct->sup_exceptState[GENERALEXCEPT].s_cause;
    cause = (cause & GETEXECCODE) >> CAUSESHIFT;    /* Get cause code */
    
    if (cause == SYSCALLEX) {
        syscallHandler(); /* Call system call handler */
    } else {
        programTrapHandler();   /* Otherwise treat as program trap */
    }
}

/***************************************************************
 *  syscallHandler - Handles Support-Level Syscalls
 *
 *  Supports TERMINATE, GETTOD, WRITEPRINTER, WRITETERMINAL,
 *  and READTERMINAL. Validates inputs and returns result or
 *  triggers trap on invalid access.
 ***************************************************************/
void syscallHandler(void) {
    support_PTR supportStruct;
    unsigned int syscallCode;
    int status, length, diskNo, sectNo;
    char *buffer;
    void *virtAddr;

    supportStruct = (support_PTR)SYSCALL(GETSUPPORTPTR, 0, 0, 0);
    
    syscallCode = supportStruct->sup_exceptState[GENERALEXCEPT].s_a0;
    
    switch (syscallCode) {
        case TERMINATE: /* SYS9 */
            SYSCALL(VERHOGEN, (int)&masterSem, 0, 0);   /* Signal termination*/
            SYSCALL(TERMINATEPROCESS, 0, 0, 0);
            break;
            
        case GETTOD: /* SYS10 */
            {
                cpu_t tod;
                STCK(tod);  /* Get time of day */
                supportStruct->sup_exceptState[GENERALEXCEPT].s_v0 = tod;
            }   
            break;
            
        case WRITEPRINTER: /* SYS11 */
            buffer = (char *)supportStruct->sup_exceptState[GENERALEXCEPT].s_a1;
            length = supportStruct->sup_exceptState[GENERALEXCEPT].s_a2;
            
            if (isValidAddr(buffer) == FALSE || length < 0 || length > CHARMAXLENGTH) {
                programTrapHandler();   /* Invalid buffer ot length */
                return;
            }
            
            status = printerOp(buffer, length);
            supportStruct->sup_exceptState[GENERALEXCEPT].s_v0 = status;
            break;
            
        case WRITETERMINAL: /* SYS12 */
            buffer = (char *)supportStruct->sup_exceptState[GENERALEXCEPT].s_a1;
            length = supportStruct->sup_exceptState[GENERALEXCEPT].s_a2;
            
            if (isValidAddr(buffer) == FALSE || length < 0 || length > CHARMAXLENGTH) {
                programTrapHandler();
                return;
            }

            status = terminalOp(TRUE, buffer, length);
            supportStruct->sup_exceptState[GENERALEXCEPT].s_v0 = status;
            break;
            
        case READTERMINAL: /* SYS13 */
            buffer = (char *)supportStruct->sup_exceptState[GENERALEXCEPT].s_a1;
            
            if (isValidAddr(buffer) == FALSE) {
                programTrapHandler();
                return;
            }
            
            /* Read terminal line 1 char at a time */
            status = terminalOp(FALSE, buffer, 1);
            supportStruct->sup_exceptState[GENERALEXCEPT].s_v0 = status;
            break;

        case DISKPUT: /* SYS14 */
            virtAddr = (void *)supportStruct->sup_exceptState[GENERALEXCEPT].s_a1;
            diskNo = supportStruct->sup_exceptState[GENERALEXCEPT].s_a2;
            sectNo = supportStruct->sup_exceptState[GENERALEXCEPT].s_a3;
            
            if (!isValidAddr(virtAddr) || diskNo == 0) {
                programTrapHandler();
                return;
            }
            
            status = diskPut(virtAddr, diskNo, sectNo);
            
            supportStruct->sup_exceptState[GENERALEXCEPT].s_v0 = status;
            break;
            
        case DISKGET: /* SYS15 */
            virtAddr = (void *)supportStruct->sup_exceptState[GENERALEXCEPT].s_a1;
            diskNo = supportStruct->sup_exceptState[GENERALEXCEPT].s_a2;
            sectNo = supportStruct->sup_exceptState[GENERALEXCEPT].s_a3;
            
            if (!isValidAddr(virtAddr) || diskNo == 0) {
                programTrapHandler();
                return;
            }
            
            status = diskGet(virtAddr, diskNo, sectNo);
            
            supportStruct->sup_exceptState[GENERALEXCEPT].s_v0 = status;
            break;
            
        case FLASHPUT: /* SYS16 */
            virtAddr = (void *)supportStruct->sup_exceptState[GENERALEXCEPT].s_a1;
            diskNo = supportStruct->sup_exceptState[GENERALEXCEPT].s_a2;
            sectNo = supportStruct->sup_exceptState[GENERALEXCEPT].s_a3;
            
            if (!isValidAddr(virtAddr)) {
                programTrapHandler();
                return;
            }
            
            status = flashPut(virtAddr, diskNo, sectNo);
            
            supportStruct->sup_exceptState[GENERALEXCEPT].s_v0 = status;
            break;
            
        case FLASHGET: /* SYS17 */
            virtAddr = (void *)supportStruct->sup_exceptState[GENERALEXCEPT].s_a1;
            diskNo = supportStruct->sup_exceptState[GENERALEXCEPT].s_a2;
            sectNo = supportStruct->sup_exceptState[GENERALEXCEPT].s_a3;
            
            if (!isValidAddr(virtAddr)) {
                programTrapHandler();
                return;
            }
            
            status = flashGet(virtAddr, diskNo, sectNo);
            
            supportStruct->sup_exceptState[GENERALEXCEPT].s_v0 = status;
            break;

        case DELAY: /* SYS18 */
            delayHandler();
            
        default:
            /* Unkown system call */
            programTrapHandler();
            return;
    }
    
    /* Skip syscall instruction*/
    supportStruct->sup_exceptState[GENERALEXCEPT].s_pc += BYTE;
    
    /* Resume user execution */
    LDST(&supportStruct->sup_exceptState[GENERALEXCEPT]);
}

/***************************************************************
 *  programTrapHandler - Handles Invalid Access or Trap
 *
 *  Signals completion to the master semaphore and terminates
 *  the current process.
 ***************************************************************/
void programTrapHandler(void) {
    SYSCALL(VERHOGEN, (int)&masterSem, 0, 0);   /* Notify master semaphore */
    SYSCALL(TERMINATEPROCESS, 0, 0, 0); /* Terminate current process */
}