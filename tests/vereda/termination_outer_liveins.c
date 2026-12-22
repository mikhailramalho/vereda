// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --max-k-step 8 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED CHECK: non-termination
// Successive entries to the inner loop have identical local counters
// but distinct enclosing iterations.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  for (unsigned i = 0; i < 4; ++i)
    for (unsigned j = 0; j < i && __VERIFIER_nondet_int(); ++j) {}
}
