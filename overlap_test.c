#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mymalloc.h"

int main() {
    char *a = (char*)malloc(100);
    char *b = (char*)malloc(100);

    if (a == NULL || b == NULL) {
        printf("Allocation failed\n");
        return 1;
    }

    memset(a, 'A', 100);
    memset(b, 'B', 100);

    int i;
    for (i = 0; i < 100; i++) {
        if (a[i] != 'A') {
            printf("Memory overlap detected\n");
            return 1;
        }
    }

    printf("No overlap detected\n");
    free(a);
    free(b);
    return 0;
}
