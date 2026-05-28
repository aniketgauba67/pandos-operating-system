#ifndef _VMSUPPORT_H_
#define _VMSUPPORT_H_

/************************** VMSUPPORT.H ******************************
 *
 *  The externals declaration file for the Virtual Memory Support Module.
 *
 *  This module provides functions related to virtual memory management
 *  and paging. It includes the TLB refill handler, swap initialization, 
 *  and the pager process.
 *
 *  Written by Aniket Gauhba & Daniel Chu
 */

#include "../h/const.h"
#include "../h/types.h"

#include "../h/deviceSupportDMA.h"

#if __has_include("/usr/include/umps3/umps/libumps.h")
#include "/usr/include/umps3/umps/libumps.h"
#else
#include "/usr/local/include/umps3/umps/libumps.h"
#endif

/* ============================== */
/* Virtual Memory Support         */
/* ============================== */

/* TLB refill exception handler */
void uTLB_RefillHandler(void);


/* Initializes data structures for swap management */
void initSwapStructs(void);

/* Pager process to handle page faults and swapping */
void Pager(void);

/***********************************************************************/

#endif
