#include <defs.h>
#include <taskman/semaphore.h>

#include <implement_me.h>

__global static struct taskman_handler semaphore_handler;

/** @brief My code : Define operation types for readability */
enum sem_op {
    SEM_OP_DOWN = 0,
    SEM_OP_UP = 1
};

struct wait_data {
    // to be passed as an argument.
    // what kind of data do we need to put here
    // so that the semaphore works correctly?

    /** @brief My code : pointer to the semaphore for handler (to wait for it) */
    struct taskman_semaphore* semaphore;
    enum sem_op op;
};

static int impl(struct wait_data* wait_data) {
    // implement the semaphore logic here
    // do not forget to check the header file

    /** Sanity checks */
    die_if_not(wait_data != NULL);
    die_if_not(wait_data->semaphore != NULL);

    // If a task has finished (resp. begins), the semaphore should be decreased (resp. increased). 
    // Task must wait if semaphore's counter is 0 (resp. max)
    if (wait_data->op == SEM_OP_DOWN) {
        if (wait_data->semaphore->count == 0) {
            return 0;
        } else { // Can proceed with DOWN if count is greater than 0
            return 1;
        }    
    } else {
        if (wait_data->semaphore->count == wait_data->semaphore->max) {
            return 0;
        } else { // Can proceed with UP if count is greater than max
            return 1;
        }
    }
}

static int on_wait(struct taskman_handler* handler, void* stack, void* arg) {
    UNUSED(handler);
    UNUSED(stack);

    return impl((struct wait_data*)arg);
}

static int can_resume(struct taskman_handler* handler, void* stack, void* arg) {
    UNUSED(handler);
    UNUSED(stack);

    return impl((struct wait_data*)arg);
}

static void loop(struct taskman_handler* handler) {
    UNUSED(handler);
}

/* END SOLUTION */

void taskman_semaphore_glinit() {
    semaphore_handler.name = "semaphore";
    semaphore_handler.on_wait = &on_wait;
    semaphore_handler.can_resume = &can_resume;
    semaphore_handler.loop = &loop;

    taskman_register(&semaphore_handler);
}

void taskman_semaphore_init(
    struct taskman_semaphore* semaphore,
    uint32_t initial,
    uint32_t max
) {
    semaphore->count = initial;
    semaphore->max = max;
}

void __no_optimize taskman_semaphore_down(struct taskman_semaphore* semaphore) {

    // Prepare the wait data
    struct wait_data wait_data;
    wait_data.semaphore = semaphore;
    wait_data.op = SEM_OP_DOWN;

    // Wait until (count > 0) and we can proceed
    taskman_wait(&semaphore_handler, &wait_data);

    // Once we return here, we have permission to decrement
    semaphore->count--;
    
}

void __no_optimize taskman_semaphore_up(struct taskman_semaphore* semaphore) {

    // Prepare the wait data
    struct wait_data wait_data;
    wait_data.semaphore = semaphore;
    wait_data.op = SEM_OP_UP;

    // Wait until (count < max) and we can proceed
    taskman_wait(&semaphore_handler, &wait_data);

    // Once we return, increment
    semaphore->count++;
    
}
