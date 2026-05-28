/****************************************************************************
 *
 * flashTest.c
 *
 * This program tests flash device I/O using SYS16 (FLASH_PUT) and
 * SYS17 (FLASH_GET). It writes known values to specific flash blocks,
 * reads them back to verify correctness, and tests flash capacity limits.
 * It also intentionally triggers traps to validate error handling.
 *
 * It demonstrates:
 * - Synchronous flash I/O with DMA buffers
 * - Use of legal and illegal memory addresses
 * - Device capacity checking
 * - Handling of program traps (divide by zero, privileged instruction)
 *
 *  Written by Aniket Gauba and Daniel Chu
 * 
 ****************************************************************************/



/* Test Flash Get and Flash Put */
#include "h/localLibumps.h"
#include "h/tconst.h"
#include "h/print.h"

#define MILLION 1000000
#define FLASH_DEV 0 /* FLASH HAS TO MATCH THE LINE IN THE UPMS3 SIMULATOR */
#define BLOCK_A 42
#define BLOCK_B 69

void main() {
    int i;
    int fstatus;
    int *buffer;

    /* Allocate 4KB buffer in segment 2 (valid U-proc space) */
    buffer = (int *)(SEG2 + (20 * PAGESIZE));

    print(WRITETERMINAL, "flashTest starts\n");

    /* === Write to BLOCK_A === */
    *buffer = 42;
    fstatus = SYSCALL(FLASH_PUT, (int)buffer, FLASH_DEV, BLOCK_A);
    if (fstatus != READY)
        print(WRITETERMINAL, "flashTest error: flash write A failed\n");
    else
        print(WRITETERMINAL, "flashTest ok: flash write A successful\n");

    /* === Write to BLOCK_B === */
    *buffer = 100;
    fstatus = SYSCALL(FLASH_PUT, (int)buffer, FLASH_DEV, BLOCK_B);
    if (fstatus != READY)
        print(WRITETERMINAL, "flashTest error: flash write B failed\n");
    else
        print(WRITETERMINAL, "flashTest ok: flash write B successful\n");

    /* === Read back BLOCK_A and check value === */
    fstatus = SYSCALL(FLASH_GET, (int)buffer, FLASH_DEV, BLOCK_A);
    if (*buffer != 42)
        print(WRITETERMINAL, "flashTest error: incorrect readback from block A\n");
    else
        print(WRITETERMINAL, "flashTest ok: block A readback correct\n");

    /* === Read back BLOCK_B and check value === */
    fstatus = SYSCALL(FLASH_GET, (int)buffer, FLASH_DEV, BLOCK_B);
    if (*buffer != 100)
        print(WRITETERMINAL, "flashTest error: incorrect readback from block B\n");
    else
        print(WRITETERMINAL, "flashTest ok: block B readback correct\n");

    /* === Try to exceed flash capacity === */
    i = 0;
    fstatus = SYSCALL(FLASH_GET, (int)buffer, FLASH_DEV, i);
    while ((fstatus == READY) && (i < MILLION)) {
        i++;
        fstatus = SYSCALL(FLASH_GET, (int)buffer, FLASH_DEV, i);
    }
    if (i < MILLION)
        print(WRITETERMINAL, "flashTest ok: flash capacity detection worked\n");
    else
        print(WRITETERMINAL, "flashTest error: capacity limit undetected\n");

    /* === Attempt invalid memory access (SEG1) === */
    SYSCALL(FLASH_GET, SEG1, FLASH_DEV, BLOCK_A);
    print(WRITETERMINAL, "flashTest error: read into SEG1 allowed\n");

    /* === Trap tests === */
    i = i / 0;
    print(WRITETERMINAL, "flashTest error: divide by 0 did not terminate\n");

    LDST(buffer);
    print(WRITETERMINAL, "flashTest error: privileged instruction did not terminate\n");

    SYSCALL(1, (int)buffer, 0, 0);
    print(WRITETERMINAL, "flashTest error: unknown syscall did not terminate\n");

    /* === Terminate === */
    SYSCALL(TERMINATE, 0, 0, 0);
}
