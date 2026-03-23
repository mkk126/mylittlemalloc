#include <stdio.h>
#include <stdlib.h>
#include "mymalloc.h"


// We will use the recitation-provided struct, two ints.
typedef struct {
    // 1 means free, 0 means allocated
    int is_free;
    // chunk size in bytes, header + payload 
    int size;
} metaData;

#define ALIGNMENT 8
#define HEADER_SIZE ((size_t)sizeof(metaData))
#define MIN_CHUNK_SIZE 16

//Our mymalloc will implement memory from a global array. The following union forces 8-bit alignment
//Since malloc returns pointers that are &heap.bytes[offset], having heap.bytes be divisible by 8 ensures that all returned pointers are 8-byte aligned. 

#define MEMLENGTH 4096
static union {
char bytes[MEMLENGTH];
double not_used;
} heap;


// 1 = initialized, 0 = not initialized
static int heap_initialized = 0;

//Walks heap and counts allocated chunks, summing payload sizes
//Payload size = chunk size - header size
//Print only if there are leaks, otherwise print nothing
static void leakDetector(){

    //Nothing leaks out of a heap that does not exist
    if(!heap_initialized){
        return;
    }

    //Beginning and End of Heap
    char *current = heap.bytes;
    char *end = heap.bytes + MEMLENGTH;

    //total trackers
    size_t totalLeakedBytes = 0;
    size_t totalLeakedObjects = 0;

    //Walk chunks using each's size field
    while(current + (int) HEADER_SIZE <= end){
        //Get current chunk's metadata
        metaData *currentMeta = (metaData*) current;

        //stop if you somehow walk off the edge of the heap
        if (current + currentMeta->size > end) {
            break;
        }

        //stop if you somehow have a chunk with nonpositive size, to avoid infinite loop
        if (currentMeta->size <= 0) {
            break;
        }
        //If chunk is allocated, add to totals
        if(currentMeta->is_free == 0){
            totalLeakedObjects++;
            totalLeakedBytes += (size_t)currentMeta->size - HEADER_SIZE;
        }

        //move to next chunk
        current += currentMeta->size;
    }

    //If there's a leak tattle
    if(totalLeakedObjects > 0){
        fprintf(stderr, "mymalloc: %zu bytes leaked in %zu objects.\n", totalLeakedBytes, totalLeakedObjects);
    }
}

//Does not require any call from the client
//Sets up heap as one big free chunk and registers the leak detector to run at exit.
static void initializeHeap(){
    //If on do nothing
    if(heap_initialized){
        return;
    }

    //Set up heap as one big free chunk
    //The header starts at heap.bytes[0], so the payload starts at heap.bytes[HEADER_SIZE]. The size of the chunk is the total size of the heap.
    metaData *initialChunk = (metaData*)heap.bytes;

    //mark free
    initialChunk->is_free = 1;

    //size is the full length of the heap
    initialChunk->size = MEMLENGTH;
    
    //Register leak detector to run at exit
    atexit(leakDetector);

    //Flag for next time
    heap_initialized = 1;
}

static void freeError(char *file, int line) {
    fprintf(stderr, "free: Inappropriate pointer (%s:%d)\n", file, line);
    exit(2);
}

void* mymalloc(size_t size, char* file, int line){
    //Call it at the beginning
    initializeHeap();

    //For error message later
    size_t requested = size;

    //treat 0 size malloc as 1 byte malloc, to avoid edge cases.
    if(size == 0){
        size = 1;
    }

    //Roundup to nearest 8 multiple
    size_t payload = (size + (ALIGNMENT - 1)) & ~(size_t)(ALIGNMENT - 1);
    //Set totalsize accordingly, and make sure its at least the minimum chunk size
    size_t totalSize = payload + HEADER_SIZE;
    //Enforce min chunk of 16
    if(totalSize < MIN_CHUNK_SIZE){
        totalSize = MIN_CHUNK_SIZE;
    }

    char *current = heap.bytes;
    char *end = heap.bytes + MEMLENGTH;

    //Walk chunks using each's size field
    while(current + (int) HEADER_SIZE <= end){
        //Get current chunk's metadata
        metaData *currentMeta = (metaData*) current;

        //stop if you somehow walk off the edge of the heap
        if (current + currentMeta->size > end) {
            break;
        }

        //If chunk is free and big enough, allocate it
        if(currentMeta->is_free == 1 && (size_t)currentMeta->size >= totalSize){
           
            //Check if we can split the chunk, and if so split it with respect to the min chunk sizes
            size_t remainder = (size_t)currentMeta->size - totalSize;
            if (remainder >= MIN_CHUNK_SIZE) {

                // First part becomes allocated.
                currentMeta->is_free = 0;
                currentMeta->size = (int)totalSize;

                // Second part becomes a new header after the allocated chunk.
                metaData *next = (metaData *)(current + totalSize);
                next->is_free = 1;
                next->size = (int)remainder;

            } else {
                // Otherwise, do not split, take entire chunk.
                currentMeta->is_free = 0;
            }

            //Return pointer to payload 
            return (void *)(current + HEADER_SIZE);
        }
        //move to next chunk
        current += currentMeta->size;
    }

    // If we get here, no free chunk could satisfy the request.
    fprintf(stderr, "malloc: Unable to allocate %zu bytes (%s:%d)\n", requested, file, line);
    return NULL;   
}
void myfree(void* ptr, char* file, int line){

    //because free can be called before malloc, we need to initialize the heap here too
    initializeHeap();

    //Free null is supposed to be a no-op.
    if(ptr == NULL){ 
        return;
    }

    //byte comparison time
    char *p = (char*)ptr;
    
    //Compute bound
    char *start = heap.bytes;
    char *end = heap.bytes + MEMLENGTH;

    //quick check if ptr is out of bounds and if not tattle
    if(p < start + (int)HEADER_SIZE || p >= end){
        freeError(file, line);
    }

    //Scan heap to find the chunk whose payload starts at ptr, if we find it, mark it free and return, otherwise tattle
    char *current = heap.bytes;
    char *prev = NULL;

    while(current + (int)HEADER_SIZE <= end){
        metaData *currentMeta = (metaData*)current;

        // stop if this chunk would extend beyond the heap
        if (current + currentMeta->size > end) {
            break;
        }
        //If this chunk's payload starts at ptr, mark it free and return
        char *payloadStart = current + HEADER_SIZE;

        //if ptr matches we found the owning chunk

        if(payloadStart == p){
            if(currentMeta->is_free == 1){
                //Double free tattle
                freeError(file, line);
            }

            //normal free
            currentMeta->is_free = 1;

            //Coalescing time, using "Forward coalescing" 

            while(1){

                //Next chunk header would be immediatel after the current chunk
                char *nextHeader = current + currentMeta->size;

                //Stop if its out of bounds
                if(nextHeader + (int)HEADER_SIZE > end){
                    break;
                }

                //Get next chunk's metadata
                metaData *nextChunk = (metaData*) nextHeader;

                //if next chunk is allocated, stop
                if(nextChunk->is_free == 0){
                    break;  
                }

                // stop if merging would push us past the heap end
                if (nextHeader + nextChunk->size > end) {
                    break;
                }

                //MERGE
                currentMeta->size += nextChunk->size;

            }

            //Coalescing with previous chunk, if its free

            if(prev != NULL){
                metaData *prevChunk = (metaData*) prev;

                //if previus chunk is free, merge
                if(prevChunk->is_free == 1){
                    prevChunk->size += currentMeta->size;
                }
            }

            return;
        }

        prev = current;
         //move to next chunk
        current += currentMeta->size;
    }

    //If we get here, we never found a chunk with a payload starting at ptr, so tattle
    freeError(file, line);
}