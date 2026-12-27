/*
 * psx_fiber_ps5.c - PS5 Zen 2 cooperative fiber backend for psx_fiber.h.
 * Replaces POSIX ucontext (not exported by PS5 libc.prx) with direct x86-64
 * System V ABI callee-saved context switches.
 */
#include "psx_fiber.h"
#include <stdint.h>
#include <stdlib.h>

typedef struct psx_fiber_ctx {
    uint64_t rbx;
    uint64_t rbp;
    uint64_t r12;
    uint64_t r13;
    uint64_t r14;
    uint64_t r15;
    uint64_t rsp;
    uint32_t mxcsr;
    uint16_t fcw;
    uint16_t pad;
} psx_fiber_ctx;

typedef struct psx_fiber_impl {
    psx_fiber_ctx   ctx;
    void           *stack;   /* NULL for the converted main thread */
    psx_fiber_entry entry;
    void           *arg;
} psx_fiber_impl;

extern void psx_fiber_swap(psx_fiber_ctx *from, const psx_fiber_ctx *to);
extern void psx_fiber_trampoline_asm(void);

__asm__(
    ".text\n"
    ".p2align 4\n"
    ".globl psx_fiber_swap\n"
    ".type psx_fiber_swap, @function\n"
    "psx_fiber_swap:\n"
    "    movq %rbx,  0(%rdi)\n"
    "    movq %rbp,  8(%rdi)\n"
    "    movq %r12, 16(%rdi)\n"
    "    movq %r13, 24(%rdi)\n"
    "    movq %r14, 32(%rdi)\n"
    "    movq %r15, 40(%rdi)\n"
    "    movq %rsp, 48(%rdi)\n"
    "    stmxcsr    56(%rdi)\n"
    "    fnstcw     60(%rdi)\n"
    "    movq  0(%rsi), %rbx\n"
    "    movq  8(%rsi), %rbp\n"
    "    movq 16(%rsi), %r12\n"
    "    movq 24(%rsi), %r13\n"
    "    movq 32(%rsi), %r14\n"
    "    movq 40(%rsi), %r15\n"
    "    movq 48(%rsi), %rsp\n"
    "    ldmxcsr    56(%rsi)\n"
    "    fldcw      60(%rsi)\n"
    "    ret\n"
    ".size psx_fiber_swap, .-psx_fiber_swap\n"
    ".p2align 4\n"
    ".globl psx_fiber_trampoline_asm\n"
    ".type psx_fiber_trampoline_asm, @function\n"
    "psx_fiber_trampoline_asm:\n"
    "    movq %r12, %rdi\n"
    "    xorl %ebp, %ebp\n"
    "    call psx_fiber_trampoline_c\n"
    "    ud2\n"
    ".size psx_fiber_trampoline_asm, .-psx_fiber_trampoline_asm\n"
);

static psx_fiber_impl *s_current = NULL;

void psx_fiber_trampoline_c(psx_fiber_impl *f)
{
    f->entry(f->arg);
    abort();
}

psx_fiber_t psx_fiber_convert_thread(void)
{
    if (!s_current) {
        psx_fiber_impl *f = (psx_fiber_impl *)calloc(1, sizeof(*f));
        if (!f) return NULL;
        f->stack = NULL;
        s_current = f;
    }
    return (psx_fiber_t)s_current;
}

psx_fiber_t psx_fiber_current(void)
{
    return (psx_fiber_t)s_current;
}

psx_fiber_t psx_fiber_create(size_t stack_size, psx_fiber_entry entry, void *arg)
{
    const size_t min_stack = 256u * 1024u;
    if (stack_size < min_stack) stack_size = min_stack;
    stack_size = (stack_size + 15u) & ~(size_t)15u;

    psx_fiber_impl *f = (psx_fiber_impl *)calloc(1, sizeof(*f));
    if (!f) return NULL;

    f->stack = malloc(stack_size);
    if (!f->stack) {
        free(f);
        return NULL;
    }
    f->entry = entry;
    f->arg   = arg;

    uintptr_t top = ((uintptr_t)f->stack + stack_size) & ~(uintptr_t)15u;
    uint64_t *sp  = (uint64_t *)top;
    *--sp = (uint64_t)(uintptr_t)psx_fiber_trampoline_asm;

    f->ctx.rsp   = (uint64_t)(uintptr_t)sp;
    f->ctx.r12   = (uint64_t)(uintptr_t)f;
    f->ctx.mxcsr = 0x1F80u;
    f->ctx.fcw   = 0x037Fu;
    return (psx_fiber_t)f;
}

void psx_fiber_switch(psx_fiber_t target)
{
    psx_fiber_impl *next = (psx_fiber_impl *)target;
    if (!next || next == s_current) return;
    psx_fiber_impl *prev = s_current;
    s_current = next;
    psx_fiber_swap(&prev->ctx, &next->ctx);
}

void psx_fiber_destroy(psx_fiber_t fiber)
{
    psx_fiber_impl *f = (psx_fiber_impl *)fiber;
    if (!f || f == s_current) return;
    free(f->stack);
    free(f);
}
