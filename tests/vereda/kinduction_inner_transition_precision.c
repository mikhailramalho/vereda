// RUN: -m32 --k-induction --max-k-step 4 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 4 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT: Proved by k-induction at bound 1
// At an immediate exit j and n are zero. After a back edge, the prior
// j < n ensures that incrementing cannot wrap or overshoot n.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned n = __VERIFIER_nondet_uint();
    unsigned j = 0;
    while (j < n) ++j;
    if (j != n) __VERIFIER_error();
  }
}
