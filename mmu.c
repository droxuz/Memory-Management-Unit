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

//Helper functions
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

// Get page and offset from logical address
static void split_logical_address(unsigned int logical, int *page, int *offset){
    unsigned int masked = logical & 0xFFFF;
    *page = (masked >> 8) & 0xFF;
    *offset = masked & 0xFF;
}

// TLB lookup 0 for miss 1 for hit 
static int tlb_lookup(int page, int *frame_out){
    for (int i = 0; i < TLB_SIZE; i++){
        if(tlb[i].valid && tlb[i].page == page){
            *frame_out = tlb[i].frame;
            return 1;
        }
    }
    return 0;
}

// FIFO TLB insert
static void tlb_insert(int page, int frame){
    tlb[next_tlb].page = page;
    tlb[next_tlb].frame = frame;
    tlb[next_tlb].valid = 1;
    next_tlb = (next_tlb + 1) % TLB_SIZE;
}

//Invalidation of victim page
static void tlb_invalidation_page(int victim_page){
    for(int i = 0; i < TLB_SIZE; i++){
        if(tlb[i].valid && tlb[i].page == victim_page){
            tlb[i].valid = 0;
        }
    }
}

static int choose_frame_for_page(void){
    if(next_free_frame < num_frames){
        int f = next_free_frame;
        next_free_frame++;
        return f;
    }
    int victim_page = -1;
    int oldest_time = INT_MAX;
    for(int p = 0; p < NUM_PAGES; p++){
        if(Page_Table[p].valid && Page_Table[p].last_used < oldest_time){
            oldest_time = Page_Table[p].last_used;
            victim_page = p;
        }
    }

    int frame = Page_Table[victim_page].frame;
    Page_Table[victim_page].valid = 0;
    tlb_invalidation_page(victim_page);
    frame_to_page[frame] = -1;
    return frame;


}

// Load page from backing store into frame
static int handle_page_fault(FILE *backing, int page){
    page_faults++;
    int frame = choose_frame_for_page();

    if(fseek(backing, page * PAGE_SIZE, SEEK_SET) != 0 ){
        perror("fseek");
        exit(1);
    }
    size_t n = fread(&physical_mem[frame * PAGE_SIZE], 1, PAGE_SIZE, backing);
    if(n != PAGE_SIZE){
        fprintf(stderr,"Error %zu fread %d\n", n, page);
        exit(1);
    }

    Page_Table[page].frame = frame;
    Page_Table[page].valid = 1;
    Page_Table[page].last_used = time_counter;
    frame_to_page[frame] = page;

    return frame;
}

//Logical Address to phsyical address and value
static void translate_address(FILE *backing, unsigned int logical, int *physical_out, signed char *value_out){
    int page, offset;
    split_logical_address(logical, &page, &offset);
    total_addresses++;
    time_counter++;

    int frame;
    if(tlb_lookup(page,&frame)){
        tlb_hits++;
    } else{
        if(Page_Table[page].valid){
            frame = Page_Table[page].frame;
        } else{
            frame = handle_page_fault(backing,page);
        }
        tlb_insert(page,frame);
    }

    Page_Table[page].last_used = time_counter;
    int physical = frame * PAGE_SIZE + offset;
    signed char value = physical_mem[physical];

    *physical_out = physical;
    *value_out = value;
}




int main(int argc, char *argv[]){
    if (argc != 4) {
        fprintf(stderr,
            "Usage: %s <num_frames> <BACKING_STORE.bin> <addresses.txt>\n",
            argv[0]);
        return 1;
    }

    num_frames = atoi(argv[1]);
    if (num_frames <= 0 || num_frames > NUM_PAGES) {
        fprintf(stderr, "Invalid num_frames: %d\n", num_frames);
        return 1;
    }

    const char *backing_name   = argv[2];
    const char *addresses_name = argv[3];

    FILE *backing = fopen(backing_name, "rb");
    if (!backing) {
        perror("fopen backing");
        return 1;
    }
    FILE *addr_fp = fopen(addresses_name, "r");
    if (!addr_fp) {
        perror("fopen addresses");
        fclose(backing);
        return 1;
    }

    /* choose output file based on num_frames */
    const char *out_name =
        (num_frames == 256) ? "output256.csv" : "output128.csv";
    FILE *out = fopen(out_name, "w");
    if (!out) {
        perror("fopen output");
        fclose(backing);
        fclose(addr_fp);
        return 1;
    }

    init_structures();

    unsigned int logical;
    while (fscanf(addr_fp, "%u", &logical) == 1) {
        int physical;
        signed char value;
        translate_address(backing, logical, &physical, &value);
        fprintf(out, "%u,%d,%d\n", logical, physical, (int)value);
    }

    /* statistics */
    double fault_rate = 0.0, tlb_hit_rate = 0.0;
    if (total_addresses > 0) {
        fault_rate   = (double)page_faults / total_addresses * 100.0;
        tlb_hit_rate = (double)tlb_hits    / total_addresses * 100.0;
    }
    fprintf(out, "Page Faults Rate,%.2f%%,\n", fault_rate);
    fprintf(out, "TLB Hits Rate,%.2f%%,", tlb_hit_rate);

    fclose(out);
    fclose(addr_fp);
    fclose(backing);
    return 0;
}