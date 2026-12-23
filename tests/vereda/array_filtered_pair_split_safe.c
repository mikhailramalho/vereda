// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: Proved by bounded reduction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The filter lies between the two stores.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
extern void abort(void);
static void require(int ok) {
  if (!ok)
    abort();
}

int main(void) {
  int left[1024], right[1024];
  for (int i = 0; i < 1024; ++i) {
    int x = __VERIFIER_nondet_int();
    int y = __VERIFIER_nondet_int();
    left[i] = x + i;
    require(x >= -100 && x <= 100 && y >= -100 && y <= 100 && x < y);
    right[i] = y + i;
  }
  for (int i = 0; i < 1024; ++i)
    if (left[i] >= right[i])
      reach_error();
}
