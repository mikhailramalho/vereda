// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The twin of termination_lasso_unset_local_false that always ends: every
// turn adds at least 1 whatever the unset kind holds.
extern int __VERIFIER_nondet_int(void);
int request(void) {
  int kind;
  if (__VERIFIER_nondet_int())
    kind = 1;
  return kind;
}
int main(void) {
  unsigned served = 0;
  while (served < 3u)
    served = served + ((unsigned)request() & 1u) + 1u;
  return 0;
}
