Names:  Mohammad Khan, [Redacted]
NetIDs: mkk126, [Redacted]

------------------------------------------------------------------------
TEST PLAN
------------------------------------------------------------------------

For each test we identify the requirement being checked, how a violation
would show up, and what the test program actually does.

1. memtest.c — Memory isolation (no overlapping allocations)

   Requirement: malloc() must return non-overlapping chunks. Writing to
   one allocated object must not corrupt any other allocated object.

   Detection: Allocate 64 objects that together fill the heap. Write a
   distinct byte pattern to each (object i is filled with byte value i).
   Then read back every byte of every object and check it still matches
   the expected value. Any overlap between chunks would cause a mismatch.

   Result: prints the number of incorrect bytes found. A correct
   allocator prints "0 incorrect bytes".

2. overlap_test.c — Two-allocation overlap check

   Requirement: Two consecutive allocations must not share any bytes.

   Detection: Allocate two 100-byte blocks. Fill the first with 'A' and
   the second with 'B'. Then verify every byte of the first block is
   still 'A'. If the allocator gave overlapping regions, writing 'B'
   would have overwritten part of the first block.

   Result: prints "No overlap detected" on success, or
   "Memory overlap detected" and exits with status 1 on failure.

3. invalid_free_test.c — Freeing a non-heap pointer

   Requirement: free() must detect and report when it is given a pointer
   that was not obtained from malloc() (e.g. a stack variable).

   Detection: Call free() on the address of a local int. The allocator
   should recognize the address is outside the heap and print an error.

   Result: prints "free: Inappropriate pointer (...)" to stderr and
   exits with status 2.

4. Double-free and interior pointer detection (tested manually / via
   the error-detection paths in myfree)

   Requirement: free() must detect (a) freeing a pointer a second time
   and (b) freeing a pointer that points into the middle of a chunk
   rather than its start.

   Detection:
   (a) Allocate a block, free it, then free the same pointer again.
       The second call should trigger the double-free error.
   (b) Allocate a block, then call free() on ptr+1 (one byte past the
       start). The allocator walks the heap and finds no chunk whose
       payload starts at that address, so it reports an error.

   Result: both cases print "free: Inappropriate pointer (...)" to
   stderr and exit with status 2.

5. Leak detection (verified by intentionally leaking memory)

   Requirement: The leak detector registered via atexit() must report
   any chunks that are still allocated when the program exits.

   Detection: Allocate one or more objects and return from main()
   without freeing them. The leak detector runs automatically at exit
   and should report the number of leaked objects and total byte count.

   Result: prints "mymalloc: N bytes leaked in M objects." to stderr.

6. memgrind.c — Stress test and timing

   Requirement: The allocator must handle a large number of malloc/free
   calls without corrupting the heap or running out of memory.

   Detection: Run five workloads 50 times each and measure elapsed time
   with gettimeofday(). If the allocator is broken (e.g. bad coalescing
   or incorrect splitting), later allocations in the workload will fail
   or return NULL, which would crash or produce wrong output.

   Workloads:
   Task 1 - malloc and immediately free a 1-byte object, 120 times.
   Task 2 - malloc 120 1-byte objects into an array, then free them all.
   Task 3 - randomly interleave allocations and frees until 120 total
            allocations have been made, then free all remaining objects.
   Task 4 - build a 60-node singly linked list (each node holds an int),
            traverse it to compute a sum, then free every node.
   Task 5 - allocate 50 blocks of varying sizes (8 to 64 bytes cycling),
            then free them all.

   Result: prints the average time per full run in microseconds.

------------------------------------------------------------------------
DESIGN NOTES
------------------------------------------------------------------------

Heap structure:
  The heap is a 4096-byte statically allocated byte array. It is divided
  into contiguous chunks. Each chunk begins with an 8-byte Header struct
  containing two ints: the total chunk size in bytes (header + payload) 
  and a flag indicating whether the chunk is free. The payload immediately 
  follows the header. Traversal works by jumping from one header to the next 
  using the stored size; no explicit pointers are needed.

Alignment:
  All payload sizes are rounded up to the nearest multiple of 8 before
  allocation. The minimum payload size is 8 bytes, making the minimum
  chunk 16 bytes (8-byte header + 8-byte payload).

Splitting:
  When a free chunk is larger than needed, it is split into two: the
  first is marked allocated and returned to the caller, and the second
  is set up as a new free chunk with its own header.

Coalescing:
  When free() is called, after marking the chunk free the allocator
  scans forward and merges any immediately following free chunks into
  one larger free chunk. It also merges with the previous chunk if free.
  This prevents fragmentation over time.

Error detection:
  free() first checks that the pointer falls within the heap's payload
  region. It then walks the heap to find a chunk whose payload starts
  at exactly that address. If none is found the pointer is invalid
  (out-of-heap or interior). If a match is found but the chunk is
  already marked free, it is a double-free. All three cases print an
  error to stderr and exit with status 2.

Leak detection:
  initializeHeap() registers leakDetector() via atexit(). At program
  exit, leakDetector() walks the entire heap and counts any chunks still
  marked allocated, reporting the total payload bytes and object count.
