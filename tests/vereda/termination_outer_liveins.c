// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --max-k-step 8
// EXPECT: ^TRUE$
// EXPECT-NOT: FALSE_TERMINATION
// Successive entries to the inner loop have identical local counters
// but distinct enclosing iterations.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  for (unsigned i = 0; i < 4; ++i)
    for (unsigned j = 0; j < i && __VERIFIER_nondet_int(); ++j) {}
}
