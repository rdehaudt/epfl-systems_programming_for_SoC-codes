#include <stdio.h>
#include <perf.h>
#include <swap.h>
#include <cache.h>
#include <spr.h>
#include <exception.h>

extern exception_handler_t _vectors[];
// !brief exception handlers definition (2.5)
void my_alignment_handler() {
   puts("Alignment error occured !\n");
}

void my_syscall_handler() {
   puts("Syscall !\n");
   printf("EPC = 0x%08x\n", SPR_READ(SPR_EPC));
}

int main () {
   /* enable the caches */
   icache_write_cfg( CACHE_DIRECT_MAPPED | CACHE_SIZE_2K | CACHE_REPLACE_FIFO );
   dcache_write_cfg( CACHE_FOUR_WAY | CACHE_SIZE_2K | CACHE_REPLACE_LRU | CACHE_WRITE_BACK );
   icache_enable(1);
   dcache_enable(1);

   /* initialize the performance counters */
   perf_init();
   perf_set_mask(PERF_COUNTER_2, PERF_INSTRUCTION_FETCH_MASK);
   perf_set_mask(PERF_COUNTER_3, PERF_ICACHE_MISS_MASK);
   perf_set_mask(PERF_SPR, SPR_EPC);
   perf_set_mask(PERF_COUNTER_1, PERF_SPR);
   printf("Hello, world from %s (%s:%2d)!\n", __func__, __FILE__, __LINE__);

   printf("no swap: 0x%04x, swap_u16: 0x%04x\n", 0xDEAD, swap_u16(0xDEAD));
   printf("no swap: 0x%08x, swap_u32: 0x%08x\n", 0xDEADBEEF, swap_u32(0xDEADBEEF));

#ifdef __OR1300__
//  !brief test of alignment exception (section 2.5)
   _vectors[EXCEPTION_ALLIGNMENT_EXCEPTION] = my_alignment_handler;

   int *addr = (int*) 0xFFFFFFFC;// choose whatever address you want (unaligned address)
   int data;
   asm volatile("l.lwz %[d], 0(%[s])" : [d]"=r"(data) : [s]"r"(addr));

   //unsigned int epc = SPR_READ(SPR_EPC);
   unsigned int eea = SPR_READ(SPR_EEA);
  // puts((char*) epc);
   puts((char*) eea);

   _vectors[EXCEPTION_SYSTEM_CALL] = my_syscall_handler;
   SYSCALL(0xAA);

#endif   
   
#ifdef __OR1300__
   perf_start();
#endif
   while (1) {

      /*Cache fetches*/ 
      perf_print_time(PERF_COUNTER_2, "cache fetches along time");
      perf_print_cycles(PERF_COUNTER_2, "cache fertches along cycles");

      /* Cache misses */ 
      perf_print_time(PERF_COUNTER_3, "cache misses along time");
      perf_print_cycles(PERF_COUNTER_3, "cache fetches along cycles");

    printf("hi\n");
    printf("cache fetches : %d\n",perf_read_counter(2));

      perf_print_time(PERF_COUNTER_RUNTIME, "runtime");
      perf_print_cycles(PERF_COUNTER_RUNTIME, "runtime");
      for (volatile int i = 0; i < 1000000; ++i) ;
   }
#ifdef __OR1300__   
   perf_stop();
#endif
   return 0;
}
