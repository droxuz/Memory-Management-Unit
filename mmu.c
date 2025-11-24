#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define PAGE_SIZE 256
#define NUM_PAGES 256
#define TLB_SIZE 16

typedef struct{
    int page;
    int frame;
    int valid;
} TLBEntry;

typedef struct{
    int frame;
    int valid;
    int last_used;
} PageTableEntry;

static TLBEntry tlb[TLB_SIZE];
static PageTableEntry Page_Table[NUM_PAGES];

static signed char physical_mem[PAGE_SIZE * NUM_PAGES];
static int frame_to_page[NUM_PAGES];
static int num_frames = 0;
static int next_free_frame = 0;

static int next_tlb = 0;
static int time_counter = 0;

static int total_addresses = 0;
static int tlb_hits = 0;
static int page_faults = 0;


static void init_structures(void){
    for (int i = 0; i < TLB_SIZE; i++){
        tlb[i].valid = 0;
    }

    for(int p = 0; p < NUM_PAGES; p++){
        Page_Table[p].valid = 0;
        Page_Table[p].last_used = 0;
    }

    for(int f = 0; f < NUM_PAGES; f++){
        frame_to_page[f] = -1;
    }
    time_counter = 0;
    next_free_frame = 0;
    total_addresses = 0;
    tlb_hits = 0;
    page_faults = 0;

}
int main(int argc, char argv[]){

}