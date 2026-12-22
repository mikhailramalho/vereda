// RUN: -m32 --max-k-step 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// A finite prefix reaches a different header whose state can recur.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_int() && x < 1000)
    ++x;
  if (x >= 3)
    while (1) {}
}
