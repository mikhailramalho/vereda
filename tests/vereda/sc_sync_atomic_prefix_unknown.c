// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: unsupported: .*atomic end.*; sequential prefix stopped at execution beyond verifier atomic marker or missing body$
// An unmatched end must cut the independent pre-spawn fallback too.
// Native markers are no-ops and the native nondeterministic choice skips the error.
#include <pthread.h>
#include "../concurrency_native.h"
void *worker(void *p) { return 0; }
int main(void) { pthread_t a; __VERIFIER_atomic_end(); if (!__VERIFIER_nondet_int()) reach_error(); pthread_create(&a,0,worker,0); pthread_join(a,0); }
