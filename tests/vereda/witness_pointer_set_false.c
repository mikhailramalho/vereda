// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The exact set includes an interior address, a separate object and null.
// The slot lags the phi by one iteration and must be checked independently.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int array[2], other, outside;
int *slot;
static void save(int *p) { slot = p; }
int main(void) {
  int *cursor = array + 1;
  slot = __VERIFIER_nondet_uint() ? array + 1 : &other;
  while (__VERIFIER_nondet_uint()) {
    if (cursor != array + 1 && cursor != &other && cursor != 0)
      reach_error();
    if (slot != array + 1 && slot != &other && slot != 0)
      reach_error();
    save(cursor);
    cursor = __VERIFIER_nondet_uint() ? array + 1 :
             (__VERIFIER_nondet_uint() ? &outside : 0);
  }
  return 0;
}
