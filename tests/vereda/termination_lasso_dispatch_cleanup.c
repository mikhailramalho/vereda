// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^FALSE_TERMINATION$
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
