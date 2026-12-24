// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops
// EXPECT: Checking bound k = 1$
// EXPECT-NOT: Checking bound k = 2$
// EXPECT: ^FALSE_REACH$
// A symbolic exit in the current loop need not wait for a fresh input
// on the other branch. The failure is reachable only after seven rounds.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
#ifdef ACYCLIC
static unsigned other(unsigned n) {
  return n < 13 ? n * 5 : n + 9;
}
#endif
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
#ifndef SINGLE
  if (__VERIFIER_nondet_uint()) {
#endif
    for (unsigned i = 0; i < n; ++i)
      if (i == 6)
        reach_error();
#ifndef SINGLE
  } else {
#ifdef ACYCLIC
    n = other(n);
#else
    while (__VERIFIER_nondet_uint())
      ++n;
#endif
  }
#endif
  return n;
}
