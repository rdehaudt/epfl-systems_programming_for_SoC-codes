#include <stdio.h>
#include <assert.h>
#include <cache.h>
#include <defs.h>
#include <locks.h>
#include <taskman/taskman.h>

#include <implement_me.h>

/// @brief Maximum number of wait handlers.
#define TASKMAN_NUM_HANDLERS 32

/// @brief Maximum number of scheduled tasks.
#define TASKMAN_NUM_TASKS 128

/// @brief Maximum total stack size.
#define TASKMAN_STACK_SIZE (256 << 10)

#define TASKMAN_LOCK_ID 2

#define TASKMAN_LOCK()             \
    do {                           \
        get_lock(TASKMAN_LOCK_ID); \
    } while (0)

#define TASKMAN_RELEASE()              \
    do {                               \
        release_lock(TASKMAN_LOCK_ID); \
    } while (0)

__global static struct {
    /// @brief Wait handlers.
    struct taskman_handler* handlers[TASKMAN_NUM_HANDLERS];

    /// @brief Number of wait handlers;
    size_t handlers_count;

    /// @brief Stack area. Contains multiple independent stacks.
    uint8_t stack[TASKMAN_STACK_SIZE];

    /// @brief Stack offset (for the next allocation).
    size_t stack_offset;

    /// @brief Scheduled tasks.
    void* tasks[TASKMAN_NUM_TASKS];

    /// @brief Number of tasks scheduled.
    size_t tasks_count;

    /// @brief True if the task manager should stop.
    uint32_t should_stop;
} taskman;

/**
 * @brief Extra information attached to the coroutine used by the task manager.
 *
 */
struct task_data {
    struct {
        /// @brief Handler
        /// @note NULL if waiting on `coro_yield`.
        struct taskman_handler* handler;

        /// @brief Argument to the wait handler
        void* arg;
    } wait;

    /// @brief 1 if running, 0 otherwise.
    int running;
};

void taskman_glinit() {
    taskman.handlers_count = 0;
    taskman.stack_offset = 0;
    taskman.tasks_count = 0;
    taskman.should_stop = 0;
}

void* taskman_spawn(coro_fn_t coro_fn, void* arg, size_t stack_sz) {
    
    // use die_if_not() statements to handle error conditions (like no memory)

    /** Sanity checks */
    TASKMAN_LOCK();

    // Number of existing tasks already full
    die_if_not(taskman.tasks_count < TASKMAN_NUM_TASKS);
    // Not enough stack available
    die_if_not(stack_sz <= TASKMAN_STACK_SIZE - taskman.stack_offset); 

    // (1) allocate stack space for the new task
    // (2) initialize the coroutine and struct task_data
    void* coro_stackptr = &taskman.stack[taskman.stack_offset];

    die_if_not(coro_stackptr != NULL);

    coro_init(coro_stackptr, stack_sz, coro_fn, arg);

    // Initialize task_data (stored in coroutine local data)
    struct task_data* task_data = (struct task_data*) coro_data(coro_stackptr);
    
    die_if_not(task_data != NULL); 

    task_data->wait.handler = NULL;
    task_data->wait.arg = arg;
    task_data->running = 0;
    
    // (3) register the coroutine in the tasks array
    taskman.tasks[taskman.tasks_count] = coro_stackptr;
    taskman.tasks_count++;

    // Increment offset
    taskman.stack_offset += stack_sz;
    TASKMAN_RELEASE();

    return coro_stackptr;
}

void taskman_loop() {

    while (!taskman.should_stop) {

        // (a) Call the `loop` functions of all the wait handlers.
        for (uint8_t i = 0; i < taskman.handlers_count; i++) {
            struct taskman_handler* h = taskman.handlers[i]; 
            if (h != NULL && h->loop != NULL) {
                TASKMAN_LOCK();
                h->loop(h);
                TASKMAN_RELEASE();
            }
        }

        // (b) Iterate over all the tasks, and resume them if.
        //        * The task is not complete.
        //        * it yielded using `taskman_yield`.
        //        * the waiting handler says it can be resumed.
        for (uint8_t i = 0; i < taskman.tasks_count; i++) {

            TASKMAN_LOCK();
            void* task_i = taskman.tasks[i];
            struct task_data* task_data = (struct task_data*) coro_data(task_i);

            die_if_not(task_data != NULL);

            // If a task is running, continue
            if(task_data->running == 1) {
                TASKMAN_RELEASE();
                continue;
            }
            
            // Terminate finished coroutines
            if (coro_completed(task_i,NULL)) {
                task_data->running = 0;
                TASKMAN_RELEASE();
                continue;
            }

            // If not waiting: resume directly
            if (task_data->wait.handler == NULL) {
                task_data->running = 1;
                TASKMAN_RELEASE();

                coro_resume(task_i);
            }

            // Ask handler if we can resume
            struct taskman_handler* h = task_data->wait.handler;
            if (h != NULL && h->can_resume != NULL) {
                if (h->can_resume(h, task_data, task_data->wait.arg)) {
                    task_data->wait.handler = NULL;
                    task_data->running = 1;
                    TASKMAN_RELEASE();

                    coro_resume(task_i);
                }
            }
            
        // after resuming, mark as not running
        TASKMAN_LOCK();
        task_data->running = 0;
        TASKMAN_RELEASE();
        }
    }
}

void taskman_stop() {
    TASKMAN_LOCK();
    taskman.should_stop = 1;
    TASKMAN_RELEASE();
}

void taskman_register(struct taskman_handler* handler) {
    TASKMAN_LOCK();
    die_if_not(handler != NULL);
    die_if_not(taskman.handlers_count < TASKMAN_NUM_HANDLERS);

    taskman.handlers[taskman.handlers_count] = handler;
    taskman.handlers_count++;
    TASKMAN_RELEASE();
}

void taskman_wait(struct taskman_handler* handler, void* arg) {
    
    void* stack = coro_stack();
    struct task_data* task_data = (struct task_data*) coro_data(stack);
    TASKMAN_LOCK();
    die_if_not(task_data != NULL);

    // I suggest that you read `struct taskman_handler` definition.
    // Call handler->on_wait, see if there is a need to yield.
    // Update the wait field of the task_data.
    // Yield if necessary.

    if (handler == NULL) {

        // Simple unconditional yield
        task_data->wait.handler = NULL;
        task_data->wait.arg = NULL;
        task_data->running = 0;
        TASKMAN_RELEASE();
        coro_yield();
        return;
    }

    if (handler->on_wait(handler, stack, arg)) {

        // No need to yield, task keeps running
        task_data->wait.handler = NULL;
        task_data->wait.arg = NULL;
        task_data->running = 1;
        TASKMAN_RELEASE();
        return; 
    }
    else {
        
        // Must wait, so we store handler & arg and then yield
        task_data->wait.handler = handler;
        task_data->wait.arg = arg;
        task_data->running = 0;
        TASKMAN_RELEASE();
        coro_yield();
        return;
    }
}

void taskman_yield() {
    taskman_wait(NULL, NULL);
}

void taskman_return(void* result) {
    coro_return(result);
}
