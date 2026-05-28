#ifndef CONSTS
#define CONSTS

/****************************************************************************
 *
 * This header file defines various constants used throughout the system,
 * including memory layout, device register mappings, status bits, 
 * exception codes, system calls, and macros.
 *
 ****************************************************************************/

/* ============================= */
/* Hardware & Software Constants */
/* ============================= */
#define PAGESIZE        4096            /* Page size in bytes */
#define WORDLEN         4               /* Word size in bytes */
#define MAXPROC         20              /* Maximum number of concurrent processes */
#define MAX_INT         0x7FFFFFFF      /* Maximum 32-bit integer value */
#define DUMMYVARCOUNT   2               /* Dummy variable count */
#define UPROCMAX 		8               /* Max number of user process */
#define SWAPPOOL_SIZE 	(2*UPROCMAX)    /* Number of pages in swap pool*/
#define BYTE 			4               /* BYtes per word */
#define CHARMAXLENGTH	128             /* Max length for a character string */
#define TWOPAGES		(2*PAGESIZE)    /* Size of two memory pages */
#define SECTOMICROSEC	1000000         /* 1 second in microseconds (disk delay conversions) */
#define MAXDEVCNT		8               /* Max number of devices per interrupt line */

/* ============================= */
/* Timer & Memory Mapped Registers */
/* ============================= */
#define RAMBASEADDR     0x10000000      /* Base address of RAM */
#define RAMBASESIZE     0x10000004      /* RAM size */
#define TODLOADDR       0x1000001C      /* Time-of-Day (TOD) clock low register */
#define INTERVALTMR     0x10000020      /* Interval timer register */
#define TIMESCALEADDR   0x10000024      /* Timescale register */
#define BIOSDATAPAGE    0x0FFFF000      /* BIOS data page */
#define PASSUPVECTOR    0x0FFFF900      /* Pass-up vector address */
#define NUCLEUSSTACK    0x20001000      /* Kernel stack top address */

/* ============================= */
/* Status Register Bit Definitions */
/* ============================= */
#define STATUS_IEc      0x00000001      /* Interrupt enable (current) */
#define STATUS_KUc      0x00000002      /* Kernel/user mode (current) */
#define STATUS_IEp      0x00000004      /* Interrupt enable (previous) */
#define STATUS_KUp      0x00000008      /* Kernel/user mode (previous) */
#define STATUS_IEo      0x00000010      /* Interrupt enable (old) */
#define STATUS_KUo      0x00000020      /* Kernel/user mode (old) */
#define STATUS_IM       0x0000FF00      /* Interrupt mask */
#define STATUS_BEV      0x00400000      /* Boot exception vector */
#define STATUS_TE       0x08000000      /* Timer enable */
#define STATUS_CU0      0x10000000      /* Coprocessor 0 usability */
#define ALLOFF          0x0             /* All status bits off */
#define IECON           0x00000001      /* Interrupt enable control */

/* ============================= */
/* Terminal Device Registers     */
/* ============================= */
#define TERM0ADDR       0x10000254      /* Terminal device 0 address */

/* ============================= */
/* Device Register Base Addresses */
/* ============================= */
#define INTBITMAP_BASE  0x10000040      /* Interrupt bitmap base address */
#define DEVREGAREA      0x10000054      /* Device register area base address */

/* ============================= */
/* Utility Constants */
/* ============================= */
#define TRUE            1                       /* Boolean true */   
#define FALSE           0                       /* Boolean false */
#define HIDDEN          static                  /* Hidden scope declaration */
#define EOS             '\0'                    /* End-of-string character */
#define NULL            ((void *)0xFFFFFFFF)    /* Null pointer definition */

/* ============================= */
/* Device Interrupts */
/* ============================= */
#define PLTINT          1   /* Processor Local Timer interrupt line */
#define INTERVALINT     2   /* Interval Timer interrupt line */
#define DISKINT         3   /* Disk interrupt line */
#define FLASHINT        4   /* Flash memory interrupt line */
#define NETWINT         5   /* Network device interrupt line */
#define PRNTINT         6   /* Printer interrupt line */
#define TERMINT         7   /* Terminal interrupt line */

#define DEVINTNUM       5   /* Number of interrupt lines used by devices */
#define DEVPERINT       8   /* Number of devices per interrupt line */
#define DEVREGLEN       4   /* Length of device register field (bytes) */
#define DEVREGSIZE      16  /* Size of device register (bytes) */

/* ============================= */
/* Semaphore Counts for Devices */
/* ============================= */
#define DEVSEM_TERM     (DEVPERINT * 2)    /* Terminal devices have 2 semaphores each */
#define DEVSEM_COUNT    ((DEVINTNUM - 1) * DEVPERINT + DEVSEM_TERM + 1) /* Total device semaphores */
#define PSEUDOCLOCK_SEM (DEVSEM_COUNT - 1) /* Pseudo clock semaphore */

/* ============================= */
/* Device Register Fields */
/* ============================= */
#define STATUS          0   /* Status register */
#define COMMAND         1   /* Command register */
#define DATA0           2   /* First data register */
#define DATA1           3   /* Second data register */

/* ================================ */
/* Terminal Device Register Fields */
/* ================================ */
#define RECVSTATUS      0   /* Receiver status */
#define RECVCOMMAND     1   /* Receiver command */
#define TRANSTATUS      2   /* Transmitter status */
#define TRANCOMMAND     3   /* Transmitter command */

/* ============================= */
/* Device Status Codes */
/* ============================= */
#define UNINSTALLED     0       /* Device not installed */
#define READY           1       /* Device ready */
#define BUSY            3       /* Device busy */
#define STATUSON        0x0F    /* Status indicator for some devices */
#define FAIL			-1      /* Generic failure return value */

/* ============================= */
/* Device Command Codes */
/* ============================= */
#define DEVCMD_RESET	0       /* Reset device */
#define ACK      		1       /* Acknowledge command */
#define DEVCMD_READ		2       /* Generic device read command */
#define DEVCMD_WRITE	3       /* Generic device write command */
#define TERM_OK			5       /* Terminal status codes */
#define TERMCMD_CHAR	2       /* Terminal Command codes */
#define PRIN_OK			1       /* Printer Status codes*/
#define PRIN_CHAR		2       /* Printer Command Codes */
#define DISKREAD        3       /* Disk read command code */
#define DISKWRITE       4       /* Disk write command code */
#define FLASHREAD DEVCMD_READ   /* Flash-specific read operation */
#define FLASHWRITE DEVCMD_WRITE /* Flash-specific write operation */
#define SEEKCYLINDER        2   /* Command code for disk seek */
#define FLASHADDRSHIFT      8
#define SEEKCYLINDERSHIFT   8
#define RWSECTORSHIFT       8
#define RWHEADSHIFT         16
#define MAXCYLINDERSHIFT    16
#define MAXHEADSHIFT        8
#define MAXCYLINDERMASK	    0xFFFF
#define MAXDISKMASK         0xFF

/* ============================= */
/* Exception Codes */
/* ============================= */
#define INTERRUPT       0               /* Interrupt exception */
#define TLBMOD          1               /* TLB modification exception */
#define TLBINVLOAD      2               /* Invalid TLB load */
#define TLBINVSTORE     3               /* Invalid TLB store */
#define ADDRINVLOAD     4               /* Address error on load */
#define ADDRINVSTORE    5               /* Address error on store */
#define BUSINVFETCH     6               /* Bus error on fetch */
#define BUSINVLDSTORE   7               /* Bus error on load/store */
#define SYSCALLEX       8               /* Syscall exception */
#define BREAKPOINT      9               /* Breakpoint exception */
#define RESERVEDINSTR   10              /* Reserved instruction */
#define COPROCESSORUNUSABLE 11         /* Coprocessor unusable */
#define ARITHMETICOVERFLOW 12          /* Arithmetic overflow */

/* ============================= */
/* SYSCALL Codes */
/* ============================= */
#define CREATEPROCESS   1               /* Create a new process */
#define TERMINATEPROCESS 2              /* Terminate a process */
#define PASSEREN        3               /* P (wait) semaphore */
#define VERHOGEN        4               /* V (signal) semaphore */
#define WAITIO          5               /* Wait for I/O */
#define GETCPUTIME      6               /* Get CPU time */
#define WAITCLOCK       7               /* Wait on pseudo clock */
#define GETSUPPORTPTR   8               /* Get support structure pointer */
#define TERMINATE       9               /* Terminate current process */
#define GETTOD          10              /* Get current time-of-day */
#define WRITEPRINTER    11              /* Write to printer */
#define WRITETERMINAL   12              /* Write to terminal */
#define READTERMINAL    13              /* Read from terminal */
#define DISKPUT			14              /* Write to disk sector */
#define DISKGET			15              /* Read from disk sector */
#define FLASHPUT		16              /* Write to flash sector */
#define FLASHGET		17              /* Read from flash sector */
#define DELAY			18              /* Delay current process */

/* ============================= */
/* Support Level Pass-Up Constants */
/* ============================= */
#define PGFAULTEXCEPT   0   /* Page fault exception */
#define GENERALEXCEPT   1   /* General exception */

/* ============================= */
/* Cause Register Access */
/* ============================= */
#define GETEXECCODE     0x0000007C  /* Mask for getting exception code */
#define CAUSESHIFT      2           /* Shiftamount for ExcCode */
#define RESINSTRCODE    0xFFFFFF28  /* Reserved instruction exception code */

/* ============================= */
/* TLB Exception Constant */
/* ============================= */
#define TLBEXCPT        3   /* TLB exception code */

/* ============================= */
/* Memory Related Constants */
/* ============================= */
#define KSEG0           0x00000000  /* Kernel segment 0 */
#define KSEG1           0x20000000  /* Kernel segment 1 */
#define KSEG2           0x40000000  /* Kernel segment 2 */
#define KUSEG           0x80000000  /* User segment */
#define RAMSTART        0x20000000  /* Start of RAM */
#define KUSEG_STACK     0xBFFFF000  /* Stack page virtual address */
#define KSTACKPAGE      0xC0000000  /* Stack pointer initial value */
#define UTEXT_ADDR      0x800000B0  /* Entry point address */

#define SWAPPOOL_START  0x20020000  /* Starting address of swap pool */
#define VALIDON         0x00000200  /* Valid bit in EntryLo */
#define ENTRYLO_DIRTY   0x00000400  /* Dirty bit in EntryLo */
#define GLOBALON        0x00000100  /* Global bit in EntryLo */
#define FREE			-1          /* Marker for unallocated resource */
#define VPNMASK         0xFFFFF000      /* Mask for VPN in EntryHi */
#define VPNSHIFT        12              /* Shift for VPN */
#define ASIDSHIFT       6               /* Shift for ASID field */
#define PFNSHIFT        12              /* Shift for PFN field */
#define PGPERPROC       32              /* Pages per process */
#define TEXT_PAGES      31              /* Number of text/data pages */
#define STACK_PAGE_IDX  31              /* Index of stack page in page table */
#define STACK_END_IDX   499             /* End index for stack arrays (500 entries) */
#define LOWBYTEMASK		0xFF            /* Maks for lowest byte */
#define LOWEBYTESHIFT	8               /* Shift for lower byte */
#define GETCHARSHIFT	8               /* Shift for extracting character */
#define FLASHBLOCKSHIFT	8               /* Flash block shift */
#define VPNBASE			0x80000         /* Base VPN */
#define VPNSTACKPAGE	0xBFFFF         /* VPN of stack page */
#define DMASTACKSTART	0x20010000      /* Start of reserved DMA stack space */
#define BACKING_STORE_BLOCK_LIMIT 32    /* Blocks [0-31] reserved for backing store */

/* ============================= */
/* Timer Values */
/* ============================= */
#define INITIALPLT      5000        /* Initial processor local timer */
#define NEVER           0xFFFFFFFF  /* Infinite time (disabled timer) */
#define PANDOS_CLOCKINTERVAL 100000UL /* Clock interval for Pandos */

/* ============================= */
/* Line Interrupt Constants */
/* ============================= */
#define LINE1INT        0x00000200  /* Line 1 interrupts */
#define LINE2INT        0x00000400  /* Line 2 interrupts */
#define LINE3INT        0x00000800  /* Line 3 interrupts */
#define LINE4INT        0x00001000  /* Line 4 interrupts */
#define LINE5INT        0x00002000  /* Line 5 interrupts */
#define LINE6INT        0x00004000  /* Line 6 interrupts */
#define LINE7INT        0x00008000  /* Line 7 interrupts */

#define LINE1           1
#define LINE2           2
#define LINE3           3
#define LINE4           4
#define LINE5           5
#define LINE6           6
#define LINE7           7

/* ============================= */
/* Device Interrupt Constants */
/* ============================= */
#define DEV0INT         0x00000001  /* Device 0 interrupts */
#define DEV1INT         0x00000002  /* Device 1 interrupts */
#define DEV2INT         0x00000004  /* Device 2 interrupts */
#define DEV3INT         0x00000008  /* Device 3 interrupts */
#define DEV4INT         0x00000010  /* Device 4 interrupts */
#define DEV5INT         0x00000020  /* Device 5 interrupts */
#define DEV6INT         0x00000040  /* Device 6 interrupts */
#define DEV7INT         0x00000080  /* Device 7 interrupts */

#define DEV0            0               
#define DEV1            1               
#define DEV2            2               
#define DEV3            3               
#define DEV4            4               
#define DEV5            5               
#define DEV6            6               
#define DEV7            7               

#define OFFSET          3   /* Offset for device calculations */

/* ============================= */
/* Macros & Calculations */
/* ============================= */
#define MIN(A,B)        ((A) < (B) ? A : B)
#define MAX(A,B)        ((A) < (B) ? B : A)
#define ALIGNED(A)      (((unsigned)(A) & 0x3) == 0)

/* Load the Interval Timer */
#define LDIT(T)         ((* ((cpu_t *) INTERVALTMR)) = (T) * (* ((cpu_t *) TIMESCALEADDR))) 

/* Read the Time-of-Day clock */
#define STCK(T)         ((T) = ((* ((cpu_t *) TODLOADDR)) / (* ((cpu_t *) TIMESCALEADDR))))

/* Calculate device register address */
#define DEV_REG_ADDR(intLine, devNum) (DEVREGAREA + ((intLine - 3) * DEVPERINT + devNum) * DEVREGSIZE)

/* Calculate device semaphore index */
#define DEV_SEM_INDEX(intLine, devNum) ((intLine - 3) * DEVPERINT + devNum)

#define RAMTOP(A) 		((A) = ((* ((memaddr *) RAMBASEADDR)) + (* ((memaddr *) RAMBASESIZE))))

#define DISABLE_INTRPT setSTATUS(getSTATUS() & ~STATUS_IEc)
#define ENABLE_INTRPT setSTATUS(getSTATUS() | STATUS_IEc)

#endif 
