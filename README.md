# proto

A lightweight, portable, stackless coroutine (protothreads) library in C for embedded systems and resource-constrained environments.

`proto` is a cleaned-up fork of Adam Dunkels' **Protothreads**, providing sequential, blocking-style control flow over event-driven loops or state machines without allocating separate per-thread stacks or relying on architecture-specific assembly.

For a detailed usage guide (in Vietnamese), see [document.md](document.md).

---

## Features

- **Zero per-thread stack overhead:** Uses a single `jmp_t` line-number continuation per instance (`proto_t`).
- **Portable C99:** No assembly or OS dependency; works on bare-metal microcontrollers, RTOS tasks, and Linux user-space applications.
- **Explicit execution states:** Clear return codes (`WAITING`, `YIELDED`, `EXITED`, `ENDED`) for straightforward integration with super-loops, timers, or finite state machines.
- **Composable sequences:** Supports waiting on conditions, cooperative yielding, and spawning/waiting on child sequences.

---

## File Structure

- `jmp.h` — Line-based local continuation type and macros (`jmp_t`, `jmp_init`, `jmp_resume`, `jmp_set`, `jmp_end`).
- `proto.h` — Protothread control structure, status codes, function prototypes, and wait/yield/spawn macros.
- `proto.c` — Implementation of the functions declared in `jmp.h` and `proto.h`. Must be compiled and linked into the project.

---

## Building

Add `proto.c` to your build along with the headers:

```sh
gcc -std=c99 -Wall -c proto.c
```

The `-Wimplicit-fallthrough` warning emitted by code that uses `proto_yield()` or `proto_wait_until()` is expected: the macros rely on a `case` label inside a `switch`.

---

## API

### Functions

| Function | Description |
| :--- | :--- |
| `void jmp_init(jmp_t *s)` | Reset a continuation to the start of its sequence. |
| `void proto_init(proto_t *pt)` | Initialize a protothread control structure before first use. |
| `int proto_is_active(int status)` | Return non-zero if a status value means the protothread is still running. |
| `int proto_schedule(int status)` | Same as `proto_is_active()`; used in `while` loops to drive a protothread. |

### Macros

| Macro | Purpose |
| :--- | :--- |
| `proto_sequence(decl)` | Declare a protothread function (returns `char`). |
| `proto_begin(pt)` / `proto_end(pt)` | Mark the body of a protothread. Must be used as a pair. |
| `proto_wait_until(pt, cond)` | Block until `cond` is true. |
| `proto_wait_while(pt, cond)` | Block while `cond` is true. |
| `proto_yield(pt)` | Return control to the caller; resume on the next call. |
| `proto_yield_until(pt, cond)` | Yield repeatedly until `cond` is true. |
| `proto_wait_sequence(pt, child)` | Block until a child protothread has finished. |
| `proto_spawn(pt, child_pt, child)` | Initialize and run a child protothread, blocking until it exits. |
| `proto_restart(pt)` | Restart the protothread from `proto_begin()`. |
| `proto_exit(pt)` | Terminate the protothread early. |

See [document.md](document.md) for parameters, semantics, and examples.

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
2. **Avoid raw `switch` statements inside a `proto_begin` / `proto_end` block:** Continuation jumping relies on a `case __LINE__` label; a `case` label inside a nested `switch` will be attached to the wrong switch.
3. **Always initialize before first use and reset on abort:** Call `proto_init(&ctx->pt)` before scheduling a sequence and whenever an external state transition cancels it mid-flight.
4. **Guard `yield` loops with ticks or events:** When using `proto_yield()` or `proto_yield_until()`, pair it with a system tick, timer, or event flag so the caller loop does not spin unnecessarily.
5. **Use at most one `proto_yield*` / `proto_wait*` per source line:** The continuation label is derived from `__LINE__`, so two on the same line produce a `duplicate case value` error.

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

---

## Changes from the Previous Version

- `jmp_init`, `proto_init`, `proto_is_active`, and `proto_schedule` are now functions instead of macros. They are defined in `proto.c`, so the project must link it.
- `jmp_t` is now `unsigned long` instead of `unsigned short`, so files longer than 65535 lines work correctly. This uses more RAM per protothread instance.
- `proto_yield()` no longer uses a local flag variable (`proto_yield_flag`).

---

## License & Attribution

Based on Protothreads originally created by Adam Dunkels (Swedish Institute of Computer Science), licensed under the 3-Clause BSD License. See the header comments in jmp.h, proto.h, and proto.c for full license details.
