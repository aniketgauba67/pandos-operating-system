#ifndef _SCHEDULER_H_
#define _SCHEDULER_H_

/************************** SCHEDULER.H ******************************
 *
 *  The externals declaration file for the Process Scheduler Module.
 *
 *  This module provides function prototypes for managing process 
 *  scheduling in the system.
 *
 *  Written by Aniket Gauba & Daniel Chu
 */

#include "../h/types.h"

extern void schedule(void);
extern void runProcess(pcb_PTR proc);

/***********************************************************************/

#endif 
