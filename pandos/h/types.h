#ifndef TYPES
#define TYPES

#include "../h/const.h"

/****************************************************************************
 *
 * This header file defines various types and structures used throughout
 * the system, including device registers, process control blocks, 
 * and support structures.
 *
 ****************************************************************************/

typedef signed int cpu_t;    /* Signed integer type for CPU time */
typedef unsigned int memaddr; /* Unsigned integer type for memory addresses */

/* ==================== */
/* Device Register      */
/* ==================== */
typedef struct {
	unsigned int d_status;   /* Device status */
	unsigned int d_command;  /* Command to the device */
	unsigned int d_data0;    /* First data register */
	unsigned int d_data1;    /* Second data register */
} device_t, *device_PTR;

/* Terminal device register field mappings */
#define t_recv_status       d_status
#define t_recv_command      d_command
#define t_transm_status     d_data0
#define t_transm_command    d_data1

/* ==================== */
/* Terminal Register    */
/* ==================== */
typedef struct {
	unsigned int recv_status;    /* Receiver status */
	unsigned int recv_command;   /* Receiver command */
	unsigned int transm_status;  /* Transmitter status */
	unsigned int transm_command; /* Transmitter command */
} termreg_t, *termreg_PTR;

/* ==================== */
/* Bus Register Area    */
/* ==================== */
typedef struct {
	unsigned int rambase;             /* Base address of RAM */
	unsigned int ramsize;             /* Size of RAM */
	unsigned int execbase;            /* Base address of execution area */
	unsigned int execsize;            /* Size of execution area */
	unsigned int bootbase;            /* Base address of boot area */
	unsigned int bootsize;            /* Size of boot area */
	unsigned int todhi;               /* High bits of time-of-day clock */
	unsigned int todlo;               /* Low bits of time-of-day clock */
	unsigned int intervaltimer;       /* Interval timer */
	unsigned int timescale;           /* Time scale */
	unsigned int TLB_Floor_Addr;      /* Floor address for TLB */
	unsigned int inst_dev[DEVINTNUM]; /* Installed devices per interrupt */
	unsigned int interrupt_dev[DEVINTNUM]; /* Devices generating interrupts */
	device_t devreg[DEVINTNUM * DEVPERINT]; /* Device register array */
} devregarea_t;

/* ==================== */
/* Pass Up Vector       */
/* ==================== */
typedef struct passupvector {
	unsigned int tlb_refill_handler;  /* TLB refill exception handler */
	unsigned int tlb_refill_stackPtr; /* Stack pointer for TLB refill handler */
	unsigned int exception_handler;   /* General exception handler */
	unsigned int exception_stackPtr;  /* Stack pointer for exception handler */
} passupvector_t;

/* ==================== */
/* Processor State      */
/* ==================== */
#define STATEREGNUM 31  /* Number of general-purpose registers */

typedef struct state_t {
	unsigned int s_entryHI;   /* TLB EntryHi register */
	unsigned int s_cause;     /* Cause register */
	unsigned int s_status;    /* Status register */
	unsigned int s_pc;        /* Program counter */
	int s_reg[STATEREGNUM];   /* General-purpose registers */
} state_t, *state_PTR;

/* ==================== */
/* Process Context      */
/* ==================== */
typedef struct context_t {
	unsigned int c_stackPtr; /* Stack pointer */
	unsigned int c_status;   /* Status register */
	unsigned int c_pc;       /* Program counter */
} context_t, *context_PTR;

/* Page Table Entry */
typedef struct pteEntry_t {
	unsigned int entryHI;  /* Contains VPN (page number) and ASID */
	unsigned int entryLO;  /* Contains PFN (frame number) and flags (Valid, Dirty, Global) */
} pteEntry_t, *pteEntry_PTR;

/* Swap Pool Entry */
typedef struct {
	int asid;                     /* Process ID (-1 for unoccupied) */
	int pageNumber;               /* Virtual page number */
	pteEntry_PTR pageTableEntry;   /* Pointer to page table entry */
} swapPoolEntry_t;

/* Support Structure */
typedef struct support_t {
	int sup_asid;                      /* Process ID (ASID) */
	state_t sup_exceptState[2];        /* Stored exception states */
	context_t sup_exceptContext[2];    /* Pass up contexts */
	pteEntry_t sup_privatePgTbl[32];   /* Process page table */
	int sup_stackTLB[500];             /* Stack for TLB handler */
	int sup_stackGen[500];             /* Stack for general exception handler */
	int sup_privateSem;                /* Private semaphore (if needed) */
} support_t, *support_PTR;

/* ==================== */
/* Process Control Block */
/* ==================== */
typedef struct pcb_t {
	/* Process queue links */
	struct pcb_t *p_next;       /* Pointer to next process in queue */
	struct pcb_t *p_prev;       /* Pointer to previous process in queue */

	/* Process tree links */
	struct pcb_t *p_parent;     /* Pointer to parent process */
	struct pcb_t *p_child;      /* Pointer to first child process */
	struct pcb_t *p_sib_next;   /* Pointer to next sibling */
	struct pcb_t *p_sib_prev;   /* Pointer to previous sibling */

	/* Process state */
	state_t p_s;                /* Processor state */
	cpu_t p_time;               /* CPU time used by process */
	int *p_semAdd;              /* Pointer to semaphore on which process is blocked */
	support_PTR p_supportStruct; /* Pointer to process support structure */
} pcb_t, *pcb_PTR;

/* ==================== */
/* Semaphore Descriptor */
/* ==================== */
typedef struct semd_t {
	struct semd_t *s_next; /* Pointer to next semaphore in the Active Semaphore List */
	int *s_semAdd;         /* Pointer to the semaphore */
	pcb_PTR s_procQ;       /* Pointer to the process queue for this semaphore */
} semd_t, *semd_PTR;

/* Delay Descriptor Node Structure */
typedef struct delayd_t {
	struct delayd_t *d_next;    /* next element on the ADL */
	cpu_t d_wakeTime;           /* wake up time in microseconds */
	support_PTR d_supStruct;     /* pointer to support structure */
} delayd_t, *delayd_PTR;

/* ==================== */
/* General-Purpose Register Aliases */
/* ==================== */
/* MIPS register mappings within the `state_t` structure */
#define s_at    s_reg[0]   /* Assembler temporary */
#define s_v0    s_reg[1]   /* Return value 0 */
#define s_v1    s_reg[2]   /* Return value 1 */
#define s_a0    s_reg[3]   /* Argument 0 */
#define s_a1    s_reg[4]   /* Argument 1 */
#define s_a2    s_reg[5]   /* Argument 2 */
#define s_a3    s_reg[6]   /* Argument 3 */
#define s_t0    s_reg[7]   /* Temporary register 0 */
#define s_t1    s_reg[8]   /* Temporary register 1 */
#define s_t2    s_reg[9]   /* Temporary register 2 */
#define s_t3    s_reg[10]  /* Temporary register 3 */
#define s_t4    s_reg[11]  /* Temporary register 4 */
#define s_t5    s_reg[12]  /* Temporary register 5 */
#define s_t6    s_reg[13]  /* Temporary register 6 */
#define s_t7    s_reg[14]  /* Temporary register 7 */
#define s_s0    s_reg[15]  /* Saved register 0 */
#define s_s1    s_reg[16]  /* Saved register 1 */
#define s_s2    s_reg[17]  /* Saved register 2 */
#define s_s3    s_reg[18]  /* Saved register 3 */
#define s_s4    s_reg[19]  /* Saved register 4 */
#define s_s5    s_reg[20]  /* Saved register 5 */
#define s_s6    s_reg[21]  /* Saved register 6 */
#define s_s7    s_reg[22]  /* Saved register 7 */
#define s_t8    s_reg[23]  /* Temporary register 8 */
#define s_t9    s_reg[24]  /* Temporary register 9 */
#define s_gp    s_reg[25]  /* Global pointer */
#define s_sp    s_reg[26]  /* Stack pointer */
#define s_fp    s_reg[27]  /* Frame pointer */
#define s_ra    s_reg[28]  /* Return address */
#define s_HI    s_reg[29]  /* HI register (for multiplication) */
#define s_LO    s_reg[30]  /* LO register (for multiplication) */

#endif
