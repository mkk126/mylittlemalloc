#include <stdio.h>
#include <stdlib.h>
#include "mymalloc.h"

int main() {
    int x = 5;
    free(&x);   /* should print error and exit(2) */
    return 0;
}
