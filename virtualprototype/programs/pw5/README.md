PW5 - PIO, interrupts, and latency’s
====================================

* The goal of this PW was at first to handle an event by detecting a change in the Virtual Prototype's PIOs using polling. 
* However, as it is very inefficient, the IRQ-driven approach was implemented. It implies enabling IRQs before handling the triggered exceptions and clearing them at the end of the exception handler.
* Finally, latency's were ran into. Using performance counters, some of them were measured : IRQ-handling latency, IRQ-activation latency and IRQ-dactivation latency.