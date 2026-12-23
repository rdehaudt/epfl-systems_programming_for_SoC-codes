PW7 - Coroutines and Multitasking
====================================

This weekly PW is divided into two parts :

* The first part deals with coroutines, which are functions that can be yielded and resumed during their execution. They can work cooperatively with others.
* The second part is about implementing a task manager in both single core implmentation and dual-core
    * Single-core : Implementation of useful primitives such as UART, semaphores and tasks managment
    * Dual-core : To prevent unpredictable events such as race conditions, task managment between core uses macros `TASKMAN_LOCK()` and `TASKMAN_RELEASE()` to mark critical sections. This ensures operations in critical sections are performed atomically. No thread can take over control while executing those sections  