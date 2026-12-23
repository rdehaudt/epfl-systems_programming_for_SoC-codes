#include <stdio.h>
#include <stddef.h>
#include <cache.h>
#include <perf.h>
#include <vga.h>
#include <swap.h>
#include <defs.h>
#include <dma.h>
#include <string.h>
#include "fractal_fxpt.h"
#include "main.h"

#define __REALLY_FAST__ 

rgb565 frameBuffer[SCREEN_WIDTH*SCREEN_HEIGHT];

int main() {
   volatile unsigned int *vga = (unsigned int *) 0X50000020;
   volatile unsigned int reg, hi;
   uint32_t *pixel;

   /** Initialize DMA ctrller and SPM buffer */
   volatile uint32_t *spm = (uint32_t*) 0XC0000000;
   volatile uint32_t *dma = (uint32_t*) DMA_BASE_ADDRESS;

   // DMA ctrller : Start address in spm
   dma[SPM_ADDRESS_ID] = swap_u32((uint32_t) &spm[0]);

   //buffer size to transfer
   dma[TRANSFER_SIZE_ID] = swap_u32(SCREEN_WIDTH/2);

   perf_init();
   perf_set_mask(PERF_COUNTER_0, PERF_ICACHE_NOP_INSERTION_MASK | PERF_STALL_CYCLES_MASK);
   perf_set_mask(PERF_COUNTER_1, PERF_BUS_IDLE_MASK);
   perf_set_mask(PERF_COUNTER_2, PERF_ICACHE_MISS_MASK);
   perf_set_mask(PERF_COUNTER_3, PERF_DCACHE_MISS_MASK);

   vga_clear();
   printf("Starting drawing a fractal\n");
   fxpt_4_28 delta = FRAC_WIDTH / SCREEN_WIDTH;

   /* enable the caches */
   icache_write_cfg( CACHE_FOUR_WAY | CACHE_SIZE_8K | CACHE_REPLACE_LRU );
   dcache_write_cfg( CACHE_DIRECT_MAPPED | CACHE_SIZE_8K | CACHE_WRITE_BACK);
   icache_enable(1);
   dcache_enable(1);

   /* Enable the vga-controller's graphic mode */
   vga[0] = swap_u32(SCREEN_WIDTH);
   vga[1] = swap_u32(SCREEN_HEIGHT);
   vga[3] = swap_u32( (unsigned int) &frameBuffer[0] );
   
   /* Clear screen */
   for (int i = 0 ; i < SCREEN_WIDTH*SCREEN_HEIGHT ; i++) frameBuffer[i]=0;

   perf_start();
#ifdef __REALLY_FAST__
   int color = (2<<16) | N_MAX;
   asm volatile ("l.nios_crc r0,%[in1],%[in2],0x21"::[in1]"r"(color),[in2]"r"(delta));
   // pixel = (uint32_t *)frameBuffer;
   uint8_t busy, error;
   fxpt_4_28 cy = CY_0;
   for (int k = 0 ; k < SCREEN_HEIGHT ; k++) {
     fxpt_4_28 cx = CX_0;
     pixel = (uint32_t*) &spm[0]; // my code
     for (int i = 0 ; i < SCREEN_WIDTH ; i+=2) {
         asm volatile ("l.nios_rrr %[out1],%[in1],%[in2],0x20":[out1]"=r"(color):[in1]"r"(cx),[in2]"r"(cy));
         *(pixel++) = color;
         cx += delta << 1;
      }
         /** Log values of busy bit and error bit */

      busy = swap_u32(dma[START_STATUS_ID]) & DMA_BUSY_BIT;
      error = swap_u32(dma[START_STATUS_ID]) & DMA_ERROR_BIT;

      /** Wait through polling until DMA-transfer has finished */
      while(busy) {
         busy = swap_u32(dma[START_STATUS_ID]) & DMA_BUSY_BIT;
         error = swap_u32(dma[START_STATUS_ID]) & DMA_ERROR_BIT;

         printf("busy: %02X \n", busy);
      }

      /** Instantiate a DMA-transfer after 1 line has been written */

      // Change address
      dma[MEMORY_ADDRESS_ID] = swap_u32((uint32_t) &frameBuffer[k*SCREEN_WIDTH]);
      // specify burst size
      dma[START_STATUS_ID] = swap_u32(15); // {1 kB, 256 B, 32 B, 1 D$-line size}
      // start DMA 
      dma[START_STATUS_ID] = swap_u32(DMA_FROM_SPM_TO_MEM);

      cy += delta;
   }
#else
   draw_fractal(frameBuffer, dma, spm, SCREEN_WIDTH,SCREEN_HEIGHT,&calc_mandelbrot_point_soft, &iter_to_colour,CX_0,CY_0,delta,N_MAX);
#endif
   dcache_flush();
   asm volatile ("l.lwz %[out1],0(%[in1])":[out1]"=r"(pixel):[in1]"r"(frameBuffer)); // dummy instruction to wait for the flush to be finished
   perf_stop();

   printf("Done\n");
   perf_print_cycles( PERF_COUNTER_2 , "I$ misses" );
   perf_print_cycles( PERF_COUNTER_3 , "D$ misses" );
   perf_print_cycles( PERF_COUNTER_0 , "Stall cycles" );
   perf_print_cycles( PERF_COUNTER_1 , "Bus idle cycles" );
   perf_print_cycles( PERF_COUNTER_RUNTIME , "Runtime cycles" );
}
