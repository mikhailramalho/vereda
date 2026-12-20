// RUN: -m32 --property termination --unwind 2
// RUN: -m64 --property termination --incremental-bmc --k-induction
// EXPECT: (repeated loop-header state|reachable closed recurrent set)
// EXPECT: ^VERIFICATION FAILED$
// Repeatedly bypassing the callback is a concrete infinite execution.
extern int __VERIFIER_nondet_int(void);
extern void (*external)(void (*)(void));
static void done(void) {}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    if (__VERIFIER_nondet_int())
      external(done);
  }
}
