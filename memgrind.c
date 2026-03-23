#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

#include "mymalloc.h"

/*
 * memgrind.c
 * Runs each workload 50 times and reports the average elapsed time
 * in microseconds per full run.
 *
 * Tasks 1-3: provided workloads.
 * Tasks 4-5: custom workloads simulating real dynamic memory usage.
 */

/* Task 1: malloc and immediately free a 1-byte object, 120 times */
static void workTask1(void) {
    int i;
    for (i = 0; i < 120; i++) {
        char *p = malloc(1);
        free(p);
    }
}

/* Task 2: malloc 120 1-byte objects, then free them all */
static void workTask2(void) {
    char *ptrs[120];
    int i;
    for (i = 0; i < 120; i++)
        ptrs[i] = malloc(1);
    for (i = 0; i < 120; i++)
        free(ptrs[i]);
}

/*
 * Task 3: randomly interleave allocations and deallocations until
 * 120 total allocations have been made, then free all remaining.
 */
static void workTask3(void) {
    char *ptrs[120];
    int live  = 0;   /* number of currently live pointers */
    int total = 0;   /* total allocations so far          */

    while (total < 120) {
        /* allocate if no live ptrs, or randomly ~50% of the time */
        if (live == 0 || rand() % 2 == 0) {
            ptrs[live++] = malloc(1);
            total++;
        } else {
            /* free a random live pointer */
            int idx = rand() % live;
            free(ptrs[idx]);
            ptrs[idx] = ptrs[--live];
        }
    }
    /* free everything that's still live */
    int i;
    for (i = 0; i < live; i++)
        free(ptrs[i]);
}

/*
 * Task 4: simulate a singly-linked list.
 * Allocate 60 nodes (each holding an int), traverse and sum, then free all.
 */
typedef struct Node {
    int val;
    struct Node *next;
} Node;

static void workTask4(void) {
    Node *head = NULL;
    int i;
    /* build list */
    for (i = 0; i < 60; i++) {
        Node *n = malloc(sizeof(Node));
        n->val  = i;
        n->next = head;
        head    = n;
    }
    /* traverse */
    volatile int sum = 0;
    Node *cur = head;
    while (cur) { sum += cur->val; cur = cur->next; }
    /* free */
    while (head) {
        Node *tmp = head->next;
        free(head);
        head = tmp;
    }
    (void)sum;
}

/*
 * Task 5: simulate a variable-size workload.
 * Repeatedly allocate chunks of varying sizes (8 to 128 bytes),
 * filling to capacity, then free them all.
 */
static void workTask5(void) {
    void *ptrs[50];
    int sizes[50];
    int i;
    for (i = 0; i < 50; i++) {
        sizes[i] = ((i % 8) + 1) * 8;   /* 8, 16, 24, …, 64, 8, … */
        ptrs[i]  = malloc((size_t)sizes[i]);
    }
    for (i = 0; i < 50; i++)
        free(ptrs[i]);
}

/* ---- Main timing loop ---- */
int main(void) {
    struct timeval start, end;
    long total = 0;
    int  runs  = 50;
    int  i;

    srand((unsigned int)time(NULL));

    for (i = 0; i < runs; i++) {
        gettimeofday(&start, NULL);
        workTask1();
        workTask2();
        workTask3();
        workTask4();
        workTask5();
        gettimeofday(&end, NULL);

        long sec  = end.tv_sec  - start.tv_sec;
        long usec = end.tv_usec - start.tv_usec;
        total += sec * 1000000L + usec;
    }

    printf("Average time per run: %ld microseconds\n", total / runs);
    return 0;
}
