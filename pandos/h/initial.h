#ifndef _INITIAL_H_
#define _INITIAL_H_

/************************** INITIAL.H ******************************
 *
 *  The externals declaration file for the System Initialization Module.
 *
 *  This module declares global variables used for process 
 *  management, scheduling, and exception handling.
 *
 *  Written by Aniket Gauhba & Daniel Chu
 */

#include "../h/types.h"

/* ============================== */
/* Global Variables               */
/* ============================== */

extern pcb_PTR readyQueue;        /* Pointer to the ready queue head */
extern pcb_PTR currentProcess;    /* Pointer to the currently executing process */
extern int processCount;          /* Total number of active processes */
extern int softBlockedCount;      /* Number of processes blocked on device I/O */
extern int devSemaphore[DEVSEM_COUNT]; /* Array of device semaphores */
extern cpu_t startTOD;            /* Start time of the current process */
extern state_PTR savedExceptState; /* Pointer to saved exception state */

/***********************************************************************/

#endif
