// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// A volatile field may change between two reads.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct state { volatile int stop; int other; };
int main(void) {
  struct state s;
  s.stop = 0;
  while (!s.stop)
    s.other = __VERIFIER_nondet_int();
  return 0;
}
