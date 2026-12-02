/* ANCHOR - LICENSE
 * Copyright (c) 2004-2006, Swedish Institute of Computer Science.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the Institute nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE INSTITUTE AND CONTRIBUTORS ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE INSTITUTE OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * @author: Adam Dunkels <adam@sics.se>
 */

#ifndef __PROTO_H__
  #define __PROTO_H__

  #include "jmp.h"

  typedef struct proto_t {
    jmp_t jmp;
  } proto_t;

  #define PROTO_STATE_WAITING 0
  #define PROTO_STATE_EXITED  1
  #define PROTO_STATE_ENDED   2
  #define PROTO_STATE_YIELDED 3

  /** ANCHOR - Initialize a protothread.
   * @param proto_t A pointer to the protothread control structure.
   */
  #define proto_init(proto_t)   jmp_init((proto_t)->jmp)

  /** ANCHOR - Declaration of a protothread function.
   * @param declaration The name and arguments of the C function implementing the protothread.
   * @note This macro is used to declare a protothread function. 
   *       Protothreads function should be declared with this macro, but can also be declared 
   *       as regular C functions that return an integer value.
   */
  #define proto_sequence(declaration) char declaration

  /** ANCHOR - Declare the start of a protothread inside the C function implementing the protothread.
   * @param proto_t A pointer to the protothread control structure.
   * @note This macro is used to declare the starting point of a protothread. It should be 
  *        placed at the start of the function in which the protothread runs. All C statements 
  *        above the proto_begin() invokation will be executed each time the protothread is scheduled.
   */
  #define proto_begin(proto_t) \
    { \
      char proto_yield_flag = 1; \
      (void)proto_yield_flag; \
      jmp_resume((proto_t)->jmp)

  /** ANCHOR - Declare the end of a protothread.
   * @param proto_t A pointer to the protothread control structure.
   * @note This macro is used for declaring that a protothread ends. 
   *       It must always be used together with a matching proto_begin() macro.
   */
  #define proto_end(proto_t) \
      jmp_end((proto_t)->jmp); \
      proto_yield_flag = 0; \
      proto_init(proto_t); \
      return PROTO_STATE_ENDED; \
    }

  /** ANCHOR - Block and wait until condition is true.
   * @param proto_t A pointer to the protothread control structure.
   * @param condition The condition.
   * @note This macro blocks the protothread until the specified condition is true.
   */
  #define proto_wait_until(proto_t, condition) \
    do { \
      jmp_set((proto_t)->jmp); \
      if(!(condition)) { \
        return PROTO_STATE_WAITING; \
      } \
    } while(0)

  /** ANCHOR - Block and wait while condition is true.
   * @param proto_t A pointer to the protothread control structure.
   * @param cond The condition.
   * @note This function blocks and waits while condition is true. See proto_wait_until().
   */
  #define proto_wait_while(proto_t, cond) proto_wait_until((proto_t), !(cond))

  /** ANCHOR - Check if a protothread is active.
   * @param status The status of the protothread.
   * @return Non-zero if the protothread is active, zero otherwise.
   */
  #define proto_is_active(status) \
    (((status) == PROTO_STATE_WAITING) || ((status) == PROTO_STATE_YIELDED))

  /** ANCHOR - Block and wait until a child protothread completes.
   * @param proto_t A pointer to the protothread control structure.
   * @param proto_sequence The child protothread with arguments
   * @note The child protothread must be manually initialized with the proto_init() function before this function is used.
   * @attention This macro schedules a child protothread. The current protothread 
   *            will block until the child protothread completes.
   */
  #define proto_wait_sequence(proto_t, proto_sequence) proto_wait_while((proto_t), proto_is_active(proto_sequence))

  /** ANCHOR - Spawn a child protothread and wait until it exits.
   * @param proto_t A pointer to the protothread control structure.
   * @param child A pointer to the child protothread's control structure.
   * @param child_proto_sequence The child protothread with arguments
   * @note This macro spawns a child protothread and waits until it exits. 
   *       The macro can only be used within a protothread.
   */
  #define proto_spawn(proto_t, child, child_proto_sequence)	\
    do { \
      proto_init((child)); \
      jmp_set((proto_t)->jmp); \
      if (proto_is_active(child_proto_sequence)) { \
        return PROTO_STATE_WAITING; \
      } \
    } while(0)

  /** ANCHOR - Restart the protothread.
   * @param proto_t A pointer to the protothread control structure.
   * @note This macro will block and cause the running protothread to restart 
   *       its execution at the place of the proto_begin() call.
   */
  #define proto_restart(proto_t) \
    do { \
      proto_init(proto_t); \
      return PROTO_STATE_WAITING; \
    } while(0)

  /** ANCHOR - Exit the protothread.
   * @param proto_t A pointer to the protothread control structure.
   * @note This macro causes the protothread to exit. If the protothread was spawned 
   *       by another protothread, the parent protothread will become unblocked 
   *       and can continue to run.
   */
  #define proto_exit(proto_t) \
    do { \
      proto_init(proto_t); \
      return PROTO_STATE_EXITED; \
    } while(0)

  /** ANCHOR - Schedule a protothread.
   * @param declaration The call to the C function implementing the protothread to
   * be scheduled
   * @note This function shedules a protothread. The return value of the
   *       function is non-zero if the protothread is running or zero if the
   *       protothread has exited.
   */
  #define proto_schedule(declaration) (proto_is_active(declaration))

  /** ANCHOR - Yield from the current protothread.
   * @param proto_t A pointer to the protothread control structure.
   * @note This function will yield the protothread, thereby allowing other
   *       processing to take place in the system.
   */
  #define proto_yield(proto_t) \
    do { \
      proto_yield_flag = 0;	\
      jmp_set((proto_t)->jmp); \
      if(proto_yield_flag == 0) {	\
        return PROTO_STATE_YIELDED;	\
      }	\
    } while(0)

  /** ANCHOR - Yield from the protothread until a condition occurs.
   * @param proto_t A pointer to the protothread control structure.
   * @param cond The condition.
   *
   * @note This function will yield the protothread, until the
   *       specified condition evaluates to true.
   */
  #define proto_yield_until(proto_t, cond) \
    do { \
      proto_yield_flag = 0;	\
      jmp_set((proto_t)->jmp); \
      if((proto_yield_flag == 0) || !(cond)) { \
        return PROTO_STATE_YIELDED;	\
      }	\
    } while(0)

#endif // __PROTO_H__
