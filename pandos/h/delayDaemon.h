#ifndef _DELAYDAEMON_H_
#define _DELAYDAEMON_H_

/************************** DELAYDAEMON.H ******************************
 *
 *  The externals declaration file for the Delay Daemon Module.
 *
 *  This module manages delayed process execution using a priority-style
 *  queue structure. It initializes the Active Delay List (ADL), creates 
 *  the delay daemon process, and handles delay system calls by managing 
 *  delayed wakeups of processes.
 *
 *  Written by Aniket Gauba & Daniel Chu
 */


#include "../h/const.h"
#include "../h/types.h"

#if __has_include("/usr/include/umps3/umps/libumps.h")
#include "/usr/include/umps3/umps/libumps.h"
#else
#include "/usr/local/include/umps3/umps/libumps.h"
#endif

/* ============================== */
/* Delay Daemon Support           */
/* ============================== */

/* Semaphore to protect access to the Active Delay List (ADL) */
extern int ADLSem;

/* Main loop of the delay daemon process */
void delayDaemon(void);

/* Initializes data structures for managing delayed processes */
void initADLStructs(void);


/* Creates and starts the delay daemon process */
void createDelayDaemon(void);


/* Handles process delays by inserting them into the ADL */
void delayHandler(void);

/***********************************************************************/

#endif

