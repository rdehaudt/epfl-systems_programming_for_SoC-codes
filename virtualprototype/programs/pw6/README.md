PW6 - DMA and compiler options
====================================

Still with the aim of speeding-up the computation of the Mandelbrot, a DMA-controller was instantiated in combination with a small SPM. It was being used instead of the cache.

* The complier optimization flags were first covered
* The DMA-transfer was implemented so the CPU is no longer tied of copying bytes to/from RAM.