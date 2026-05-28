#ifndef _EXCEPTIONS_H_
#define _EXCEPTIONS_H_

/************************** EXCEPTIONS.H ******************************
 *
 *  The externals declaration file for the Exception Handling Module.
 *
 *  This module provides function prototypes for handling system calls, 
 *  program traps, and TLB exceptions. It also includes helper functions 
 *  for saving and restoring process states.
 *
 *  Written by Aniket Gauba & Daniel Chu
 */

#include "../h/types.h"

/* Function Prototypes */
extern void 	copyState 		(state_PTR source, state_PTR dest);
extern void 	saveCurrentState (void);
extern void 	passUp 			(int exceptionType);
extern void 	handleSyscall 	(void);
extern void 	handleProgramTrap (void);
extern void 	handleTLB 		(void);

/***********************************************************************/

#endif
