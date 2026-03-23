CC=gcc
CFLAGS=-Wall -Wextra -std=c11 -g

all: memgrind memtest overlap_test invalid_free_test

mymalloc.o: mymalloc.c mymalloc.h
	$(CC) $(CFLAGS) -c mymalloc.c

memgrind: memgrind.c mymalloc.o
	$(CC) $(CFLAGS) -o memgrind memgrind.c mymalloc.o

memtest: memtest.c mymalloc.o
	$(CC) $(CFLAGS) -o memtest memtest.c mymalloc.o

overlap_test: overlap_test.c mymalloc.o
	$(CC) $(CFLAGS) -o overlap_test overlap_test.c mymalloc.o

invalid_free_test: invalid_free_test.c mymalloc.o
	$(CC) $(CFLAGS) -o invalid_free_test invalid_free_test.c mymalloc.o

clean:
	rm -f *.o memgrind memtest overlap_test invalid_free_test
