// RUN: -m32 --property termination --incremental-bmc --k-induction --max-k-step 6
// RUN: -m64 --property termination --incremental-bmc --k-induction --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// kind is read before it is set when the input is 0. It then holds one
// arbitrary value, as everywhere in Vereda, and a run that never sets it and
// finds it other than 1 serves nothing forever. Running this natively reads
// an indeterminate value.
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
    if (request() == 1)
      served = served + 1u;
  return 0;
}
