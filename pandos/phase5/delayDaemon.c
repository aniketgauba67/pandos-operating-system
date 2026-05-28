/******************************* delayDaemon.c ***************************************
 *
 *  Module: Delay Daemon
 *
 *  This module implements the delay facility using the SYS18 system call, which allows 
 *  user-level processes to suspend execution for a specified number of seconds.
 *
 *  The implementation includes:
 *  
 *  A delay daemon process that wakes up sleeping processes once their requested
 *  delay has expired.
 *  An Active Delay List (ADL) that tracks sleeping processes sorted by wake-up time.
 *  A free list of delay descriptors used to track individual delay requests.
 *  Mutual exclusion via a binary semaphore (`ADLSem`) to protect shared structures.
 *
 *  Data Structures Used:
 *
 *  delayd_t: Each descriptor stores a support structure pointer and wake-up time.
 *  delaydList: An array of delay descriptors (UPROCMAX + 1) used for ADL and free list.
 *  delaydFree_h: Head pointer to the free list.
 *  delayd_h: Head pointer to the Active Delay List, ending in a dummy node.
 *
 *  This module ensures:
 *  
 *  Reliable and accurate process sleeping using the µMPS3 TOD clock.
 *  Safe insertion and removal from the delay list with synchronization.
 *
 *  Written by Aniket Gauba & Daniel Chu
 *
 *************************************************************************************/

#include "../h/delayDaemon.h"

void debugD (int a, int b, int c, int d) {
	int i;
	i = 0;
	i++;
}

int ADLSem;									/* Binary semaphore for ADL mutual exclusion */
HIDDEN delayd_PTR delayd_h;					/* Head pointer to Active Delay List */
HIDDEN delayd_PTR delaydFree_h;				/* Head pointer to Free List */
HIDDEN delayd_t delaydList[UPROCMAX + 1];	/* Delay descriptor pool (+1 dummy tail) */

/***************************************************************
 *  allocDelayd - Allocates a Delay Descriptor
 *
 *  Removes and returns the first descriptor from the Free List.
 *
 *  Returns:
 *    - Pointer to allocated descriptor if available.
 *    - NULL if the Free List is empty.
 ***************************************************************/
HIDDEN delayd_PTR allocDelayd(void) {
	/* Return NULL if the Free List is empty */
	if (delaydFree_h == NULL)
		return NULL;

	delayd_PTR d;

	/* Take the first descriptor from the Free List */	
	d = delaydFree_h;

	/* Move the Free List head to the next descriptor */
	delaydFree_h = d->d_next;

	/* Clear the next pointer of the allocated descriptor */
	d->d_next = NULL; 
	
	/* Return the allocated descriptor */
	return d;
}

/***************************************************************
 *  freeDelayd - Frees a Delay Descriptor
 *
 *  Returns a descriptor to the Free List.
 *
 *  Parameters:
 *    - d: Pointer to the descriptor to be freed
 ***************************************************************/
HIDDEN void freeDelayd(delayd_PTR d) {
	/* Ignore null pointer inputs */
	if (d == NULL) return;
	
	/* Link the freed descriptor to the front of the Free List */
	d->d_next = delaydFree_h;

	/* Update the Free List head to this descriptor */
	delaydFree_h = d;
}


/***************************************************************
 *  insertDelayd - Inserts a Descriptor into the ADL
 *
 *  Inserts `d` into the Active Delay List in ascending order
 *  of wake-up time.
 *
 *  Parameters:
 *    - d: Pointer to the delay descriptor
 ***************************************************************/
HIDDEN void insertDelayd(delayd_PTR d) {
    delayd_PTR curr, prev;
    
	/* Ignore null input */
    if (d == NULL) return;
    
	/* Start traversal from the dummy head of the ADL */
    curr = delayd_h->d_next;
    prev = delayd_h;
    
	/* Traverse until we find the correct spot based on wake-up time */
    while (curr != NULL && curr->d_wakeTime < d->d_wakeTime) {
        prev = curr;
        curr = curr->d_next;
    }
    
	/* Insert the descriptor between prev and curr */
    d->d_next = curr;
    prev->d_next = d;
}

/***************************************************************
 *  removeExpired - Removes Expired Entries from the ADL
 *
 *  Checks the head of the ADL and removes the first node
 *  whose wake-up time is less than or equal to `currTime`.
 *
 *  Parameters:
 *    - currTime: Current TOD time
 *
 *  Returns:
 *    - Pointer to the expired delay descriptor
 *    - NULL if none are expired
 ***************************************************************/
HIDDEN delayd_PTR removeExpired(cpu_t currTime) {
    /* Return NULL if ADL is uninitialized, empty,or the next process hasn't reached its wake-up time */
	if (delayd_h == NULL || delayd_h->d_next == NULL || delayd_h->d_next->d_wakeTime > currTime)
        return NULL;
    
    delayd_PTR expired;

	/* Remove the first descriptor from the ADL */
    expired = delayd_h->d_next;
    delayd_h->d_next = expired->d_next;

	/* Detach the expired descriptor from the list */
    expired->d_next = NULL;
    
	/* Return the expired descriptor to be processed */
    return expired;
}

/***************************************************************
 *  delayDaemon - Periodically Unblocks Expired Delays
 *
 *  Woken by the clock device, the delay daemon checks the ADL
 *  and unblocks any processes whose delay has expired.
 ***************************************************************/
void delayDaemon(void) {
	while(TRUE) {
		delayd_PTR expired;
		cpu_t currTime;
		support_PTR proc;

		/* Wait for the next clock tick interrupt (from Interval Timer) */
		SYSCALL(WAITCLOCK, 0, 0, 0);
		
		/* Acquire mutual exclusion on the Active Delay List */
		SYSCALL(PASSEREN, (int)&ADLSem, 0, 0);

		/* Get the current Time of Day */
		STCK(currTime);
		
		/* Loop to remove and process all expired delay descriptors */
		while ((expired = removeExpired(currTime)) != NULL) {
			/* Retrieve the associated support structure */
            proc = expired->d_supStruct;
			/* If a process is associated with this descriptor, unblock it */
            if (proc != NULL) {
                SYSCALL(VERHOGEN, (int)&(proc->sup_privateSem), 0, 0);
            }
            /* Return the descriptor to the Free List */
            freeDelayd(expired);
        }
		/* Release the ADL lock */
		SYSCALL(VERHOGEN, (int)&ADLSem, 0, 0);
	}
}


/***************************************************************
 *  initADLStructs - Initializes ADL and Free List
 *
 *  Sets up the delay descriptor structures, initializes
 *  the dummy tail node and semaphore.
 ***************************************************************/
void initADLStructs(void) {
    int i;
    
	/* Initialize the binary semaphore for ADL access (unlocked) */
    ADLSem = 1;
    
    /* Start with an empty free list */
    delaydFree_h = NULL;

	/* Link the first UPROCMAX delay descriptors into the free list */
    for (i = 0; i < UPROCMAX; i++) {
        delaydList[i].d_next = delaydFree_h;
        delaydFree_h = &delaydList[i];
    }
    
    /* Use the last descriptor as a dummy tail node for the ADL */
    delayd_h = &delaydList[UPROCMAX];
    delayd_h->d_next = NULL;		/* No next descriptor */
    delayd_h->d_wakeTime = NEVER;	/* Sentinel wake-up time (never expires) */
    delayd_h->d_supStruct = NULL;	/* No associated process */
}

/***************************************************************
 *  createDelayDaemon - Spawns the Delay Daemon Process
 *
 *  Allocates and initializes the PCB and state for the
 *  delay daemon and creates it using SYS2.
 ***************************************************************/
void createDelayDaemon(void) {
    int i;
    state_t delayState;
    memaddr ramtop;

	 /* Retrieve the top of RAM for setting up the stack pointer */
    RAMTOP(ramtop);
    
    /* Zero out all general-purpose registers in the process state */
    for (i = 0; i < STATEREGNUM; i++)
        delayState.s_reg[i] = 0;
    
	/* Set the program counter and T9 (function pointer) to delayDaemon */
    delayState.s_pc = delayState.s_t9 = (memaddr)delayDaemon;

	/* Assign the stack pointer 2 pages below RAMTOP */
    delayState.s_sp = ramtop - (2 * PAGESIZE);
    
    /* Set processor status: enable timer interrupt and kernel mode */
    delayState.s_status = ALLOFF | STATUS_IEp | STATUS_TE;

	/* Set entryHI with ASID 0 (kernel) */
    delayState.s_entryHI = 0 << ASIDSHIFT;

	/* Create the delay daemon process using SYS2 */
    SYSCALL(CREATEPROCESS, (int)&delayState, 0, 0);
}

/***************************************************************
 *  delayHandler - Handles SYS18 Delay System Call
 *
 *  Reads delay time from the syscall argument, computes the
 *  wake-up time, inserts the process into the ADL, and blocks
 *  until the delay expires.
 ***************************************************************/
void delayHandler(void) {
	support_PTR supStruct;
	state_PTR state;
	int delayTimeSec;
	cpu_t currTime, wakeTime;
	delayd_PTR d;

	/* Retrieve the support structure for the current process */
	supStruct = (support_PTR)SYSCALL(GETSUPPORTPTR, 0, 0, 0);

	/* Access the general exception state */
	state = &(supStruct->sup_exceptState[GENERALEXCEPT]);

	/* Extract delay time (in seconds) from syscall argument A1 */
	delayTimeSec = state->s_a1;
	
	/* Terminate process if delay time is negative */
	if (delayTimeSec < 0) {
		SYSCALL(TERMINATE, 0, 0, 0);
	}

	/* Get current time from Time of Day clock */
	STCK(currTime);

	/* Calculate the wake-up time in microseconds */
	wakeTime = currTime + (delayTimeSec * 1000000);

	/* Acquire mutex lock to access the Active Delay List */
	SYSCALL(PASSEREN, (int)&ADLSem, 0, 0);

	debugD(69, 69, 69, 26);

	/* Allocate a delay descriptor from the Free List */
	d = allocDelayd();

	/* If allocation fails, release mutex and terminate */
	if (d == NULL) {
		SYSCALL(VERHOGEN, (int)&ADLSem, 0, 0);
		SYSCALL(TERMINATE, 0, 0, 0);
	}
	
	/* Fill in descriptor fields */
	d->d_wakeTime = wakeTime;
	d->d_supStruct = supStruct;
	
	/* Insert the descriptor into the ADL in sorted order */
	insertDelayd(d);
	
	/* Skip over the syscall instruction on return */
	state->s_pc += BYTE;
	
	/* Block with interrupts disabled to avoid race conditions */
	DISABLE_INTRPT;
	
	/* Release the ADL mutex */
	SYSCALL(VERHOGEN, (int)&ADLSem, 0, 0);

	/* Block the process on its private semaphore */
	SYSCALL(PASSEREN, (int)&(supStruct->sup_privateSem), 0, 0);
	
	ENABLE_INTRPT;
	
	/* Resume user process after being unblocked by delayDaemon */
	LDST(state);
}
