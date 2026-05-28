/****************************************************************************
 *
 * reverseString.c
 *
 * This program reads a string from the terminal, reverses it in place,
 * and prints the reversed string back to the terminal.
 *
 * It demonstrates:
 * - Use of SYSCALL to interact with terminal I/O
 * - Basic string manipulation logic
 *
 * Constants:
 * - WRITETERMINAL: used for output to terminal
 * - READTERMINAL: used to read input from terminal
 * - TERMINATE: ends the user process
 *
 *  Written by Aniket Gauhba & Daniel Chu
 * 
 ****************************************************************************/

#include "h/localLibumps.h"
#include "h/tconst.h"
#include "h/print.h"

int main() {
    char str[30], temp;
    int len, i;

    print(WRITETERMINAL, "Enter a string: ");
    len = SYSCALL(READTERMINAL, (int)&str[0], 0, 0);
    str[len] = '\0';

    for (i = 0; i < len / 2; i++) {
        temp = str[i];
        str[i] = str[len - 1 - i];
        str[len - 1 - i] = temp;
    }

    print(WRITETERMINAL, "Reversed string: ");
    print(WRITETERMINAL, str);
    print(WRITETERMINAL, "\n");

    SYSCALL(TERMINATE, 0, 0, 0);
}
