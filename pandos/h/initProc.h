#ifndef _INITPROC_H_
#define _INITPROC_H_


/************************** INITPROC.H ******************************
 *
 *  The externals declaration file for the Init Process Module.
 *
 *  This module provides the interface for the initial user-level
 *  process (`test`) and interrupt control functions.
 *  It includes setup and control utilities for virtual memory
 *  and exception handling in user mode.
 *
 *  Written by Aniket Gauhba & Daniel Chu
 */

#include "../h/const.h"
#include "../h/types.h"

#include "../h/sysSupport.h"
#include "../h/vmSupport.h"
#include "../h/delayDaemon.h"
#include "../h/deviceSupportDMA.h"

#if __has_include("/usr/include/umps3/umps/libumps.h")
#include "/usr/include/umps3/umps/libumps.h"
#else
#include "/usr/local/include/umps3/umps/libumps.h"
#endif

/* ============================== */
/* Function Prototypes            */
/* ============================== */

/* Entry point for the initial user-level process */
void test (void);


/***********************************************************************/

#endif