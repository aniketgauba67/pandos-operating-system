#ifndef _SYSSUPPORT_H_
#define _SYSSUPPORT_H_


/************************** SYSSUPPORT.H ******************************
 *
 *  The externals declaration file for the System Support Module.
 *
 *  This module defines exception and syscall handlers for support-level
 *  processes (U-procs), as well as external declarations for kernel-level 
 *  interrupt control routines.
 *
 *  This module provides:
 *
 *  - `generalExceptionHandler` — Delegates to syscall or trap handler
 *  - `syscallHandler`          — Handles SYSCALLs 9–13 (e.g., I/O, terminate)
 *  - `programTrapHandler`      — Cleans up on unhandled exceptions
 *  - `disableINTRPT`, `enableINTRPT` — Global interrupt control utilities
 *
 *  Written by Aniket Gauhba & Daniel Chu
 *
 **********************************************************************/
#include "../h/types.h"

#include "../h/deviceSupportDMA.h"

#if __has_include("/usr/include/umps3/umps/libumps.h")
#include "/usr/include/umps3/umps/libumps.h"
#else
#include "/usr/local/include/umps3/umps/libumps.h"
#endif

/* ============================== */
/* Exception Handler Prototypes   */
/* ============================== */


/* Handles general exceptions by dispatching to appropriate handler */
void generalExceptionHandler(void);


/* Handles system call exceptions (SYSCALLs 9–13) */
void syscallHandler(void);

/* Handles invalid memory accesses and program traps */
void programTrapHandler(void);


/***********************************************************************/

#endif