// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: (repeated loop-header state|reachable closed recurrent set)
extern int __VERIFIER_nondet_int(void);
extern void cleanup(void);
static int log_event(int initial, ...) {
  return initial;
}
int main(void) {
  if (log_event(0, 42))
    return 0;
  while (__VERIFIER_nondet_int()) {}
  cleanup();
  return 0;
}
