// RUN: -m32 --max-k-step 5 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m32 --max-k-step 5 --incremental-bmc --k-induction-parallel --property-file %S/properties/unreach-call.prp
// RUN: -m64 --max-k-step 5 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --max-k-step 5 --incremental-bmc --k-induction-parallel --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// At bound one the call stops inside sum. The missing outer back edge
// cannot retire the loop, since the other branch can prove its own step.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);

__attribute__((noinline)) int sum(int *a, int n) {
  int s = 0;
  for (int j = 0; j < n; ++j)
    s += a[j];
  return s;
}

int main(void) {
  int a[4] = {1, 2, 3, 4};
  int s = 0;
  if (__VERIFIER_nondet_int()) {
    for (int i = 0; i < 2; ++i)
      s += sum(a, 4);
    if (s != 19)
      reach_error();
  } else {
    for (int j = 0; j < 4; ++j)
      s += a[j];
  }
  return s;
}
