/* SPDX-License-Identifier: GPL-3.0-only */
/* <pthread.h> for the clang / wasi-libc build of the browser module (build_desk.sh): one thread, the CPU lock's owner
 * (emu_hal_fw.h) is always it. (Emscripten has its own.) */
#pragma once
typedef unsigned long pthread_t;
static inline pthread_t pthread_self(void) { return 1u; }
static inline int pthread_equal(pthread_t a, pthread_t b) { return a == b; }
