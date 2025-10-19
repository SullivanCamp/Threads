#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include "threading.h"

extern struct worker_context contexts[NUM_CTX];
extern uint8_t current_context_idx;

void t_init(void) {
    for (int i = 0; i < NUM_CTX; i++) {
        contexts[i].state = INVALID;
    }

    getcontext(&contexts[0].context);
    contexts[0].state = VALID;
    current_context_idx = 0;
}

int32_t t_create(fptr foo, int32_t arg1, int32_t arg2) {
    volatile int idx = -1;
    int i;

    for (i = 1; i < NUM_CTX; i++) {
        if (contexts[i].state == INVALID) {
            idx = i;
            break;
        }
    }

    if (idx == -1) {
        return 1;
    }

    ucontext_t *ctx = &contexts[idx].context;
    getcontext(ctx);

    ctx->uc_stack.ss_sp = malloc(STK_SZ);
    if (ctx->uc_stack.ss_sp == NULL) {
        return 1;
    }

    ctx->uc_stack.ss_size = STK_SZ;
    ctx->uc_stack.ss_flags = 0;
    ctx->uc_link = NULL;

    makecontext(ctx, (ctx_ptr) foo, 2, arg1, arg2);
    contexts[idx].state = VALID;
    return 0;
}

int32_t t_yield(void) {
    int curr = (int) current_context_idx;
    int next = -1;

    for (int offset = 1; offset <= NUM_CTX; offset++) {
        int candidate = (curr + offset) % NUM_CTX;
        if (contexts[candidate].state == VALID && candidate != curr) {
            next = candidate;
            break;
        }
    }

    if (next == -1) {
        return -1;
    }

    current_context_idx = (uint8_t) next;
    (void) swapcontext(&contexts[curr].context, &contexts[next].context);

    int valid_count = 0;
    for (int i = 0; i < NUM_CTX; i++) {
        if (i != (int) current_context_idx && contexts[i].state == VALID) {
            valid_count++;
        }
    }

    return valid_count;
}

void t_finish(void) {
    int curr = (int) current_context_idx;

    free(contexts[curr].context.uc_stack.ss_sp);
    contexts[curr].state = DONE;

    int next = -1;
    for (int offset = 1; offset <= NUM_CTX; offset++) {
        int candidate = (curr + offset) % NUM_CTX;
        if (contexts[candidate].state == VALID) {
            next = candidate;
            break;
        }
    }

    if (next == -1) {
        for (int i = 0; i < NUM_CTX; i++) {
            if (contexts[i].state != INVALID) {
                free(contexts[i].context.uc_stack.ss_sp);
                contexts[i].state = INVALID;
            }
        }
        exit(0);
    }

    current_context_idx = (uint8_t) next;
    setcontext(&contexts[next].context);
}

