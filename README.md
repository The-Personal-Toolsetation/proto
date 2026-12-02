# proto

A lightweight, portable, stackless coroutine (protothreads) library in pure C for embedded systems and resource-constrained environments.

`proto` is a cleaned-up fork of Adam Dunkels' **Protothreads**, providing sequential, blocking-style control flow over event-driven loops or state machines without allocating separate per-thread stacks or relying on architecture-specific assembly.

---

## Features

- **Zero per-thread stack overhead:** Uses a single `jmp_t` (`unsigned short`) line-number continuation per instance (`struct proto_t`).
- **Pure ANSI C:** No assembly or OS dependency; works on bare-metal microcontrollers, RTOS tasks, and Linux user-space applications.
- **Explicit execution states:** Clear return codes (`WAITING`, `YIELDED`, `EXITED`, `ENDED`) for straightforward integration with super-loops, timers, or finite state machines.
- **Composable sequences:** Supports waiting on conditions, cooperative yielding, and spawning/waiting on child sequences.

---

## File Structure

- `jmp.h` — Line-based local continuation macros (`jmp_init`, `jmp_resume`, `jmp_set`, `jmp_end`).
- `proto.h` — Core protothread control structure, status codes, wait/yield/spawn macros, and scheduler helpers.

---

## Status Codes

| Macro | Value | Description |
| :--- | :---: | :--- |
| `PROTO_STATE_WAITING` | `0` | Blocked at a wait macro until a condition becomes true |
| `PROTO_STATE_EXITED` | `1` | Terminated early via `proto_exit()` |
| `PROTO_STATE_ENDED` | `2` | Completed normally by reaching `proto_end()` |
| `PROTO_STATE_YIELDED` | `3` | Voluntarily hands control back to the scheduler and resumes at the next step on the following call |

---

## Usage Constraints & Best Practices

1. **Do not rely on stack local variables across wait/yield points:** Because `proto` unwinds the C call stack on every `proto_wait_*` or `proto_yield*`, standard automatic local variables lose their values between calls. Store persistent variables (counters, timestamps, buffers, flags) inside a dedicated context `struct`.
2. **Avoid raw `switch` statements inside a `proto_begin` / `proto_end` block:** Continuation jumping relies on a `switch (__LINE__)` expansion; nesting another `switch` inside the same function body can collide with case labels.
3. **Always initialize before first use and reset on abort:** Call `proto_init(&ctx->pt)` before scheduling a sequence and whenever an external state transition cancels it mid-flight.
4. **Guard `yield` loops with ticks or events:** When using `proto_yield()` or `proto_yield_until()`, pair it with a system tick, timer, or event flag so the caller loop does not spin unnecessarily.

---

## Quick Example

```c
#include <stdbool.h>
#include <stdint.h>
#include "proto.h"

typedef struct {
    proto_t pt;
    uint32_t deadline_ms;
    bool ack_received;
} handshake_ctx_t;

static proto_sequence(handshake_run(handshake_ctx_t *ctx, uint32_t now_ms)) {
    proto_begin(&ctx->pt);

    /* Step 1: Send request and set timeout */
    ctx->ack_received = false;
    ctx->deadline_ms = now_ms + 100U;

    /* Step 2: Wait for response or timeout */
    proto_wait_until(&ctx->pt, ctx->ack_received || (now_ms >= ctx->deadline_ms));

    if (!ctx->ack_received) {
        proto_exit(&ctx->pt);
    }

    /* Step 3: Yield once before finalization */
    proto_yield(&ctx->pt);

    proto_end(&ctx->pt);
}

int main(void) {
    handshake_ctx_t ctx;
    uint32_t now_ms = 0;

    proto_init(&ctx.pt);

    while (proto_schedule(handshake_run(&ctx, now_ms))) {
        /* Advance system tick / poll hardware events */
        now_ms++;
    }

    return 0;
}
```

## License & Attribution

Based on Protothreads originally created by Adam Dunkels (Swedish Institute of Computer Science), licensed under the 3-Clause BSD License. See the header comments in jmp.h and proto.h for full license details.
