// Native checks use real pthreads; each assertion follows a successful join.
#pragma once
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
static void __VERIFIER_atomic_begin(void) {}
static void __VERIFIER_atomic_end(void) {}
static int __VERIFIER_nondet_int(void) { return 1; }
#else
extern void reach_error(void);
extern void __VERIFIER_atomic_begin(void);
extern void __VERIFIER_atomic_end(void);
extern int __VERIFIER_nondet_int(void);
#endif
