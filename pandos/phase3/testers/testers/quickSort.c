/****************************************************************************
 *
 * quickSort.c
 *
 * This program demonstrates the QuickSort algorithm on a static integer array.
 * It sorts the array in-place and prints confirmation messages after sorting.
 *
 * It demonstrates:
 * - In-place sorting via recursion
 * - Partitioning logic
 * - Use of SYSCALL for process termination
 *
 * Constants:
 * - WRITETERMINAL: used for output to terminal
 * - TERMINATE: ends the user process
 *
 *  Written by Aniket Gauhba & Daniel Chu
 * 
 ****************************************************************************/


#include "h/localLibumps.h"
#include "h/tconst.h"
#include "h/print.h"

void swap(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

int partition(int arr[], int low, int high) {
    int pivot = arr[high];
    int i = low - 1, j;
    for (j = low; j < high; j++) {
        if (arr[j] <= pivot) {
            i++;
            swap(&arr[i], &arr[j]);
        }
    }
    swap(&arr[i + 1], &arr[high]);
    return i + 1;
}

void quickSort(int arr[], int low, int high) {
    if (low < high) {
        int p = partition(arr, low, high);
        quickSort(arr, low, p - 1);
        quickSort(arr, p + 1, high);
    }
}

int main() {
    int arr[7] = {42, 17, 8, 99, 23, 4, 15};
    int i;

    print(WRITETERMINAL, "QuickSort Test Starts\n");

    quickSort(arr, 0, 6);

    for (i = 0; i < 7; i++) {
        print(WRITETERMINAL, "Element sorted\n");
    }

    print(WRITETERMINAL, "QuickSort Test Completed\n");
    SYSCALL(TERMINATE, 0, 0, 0);
}
