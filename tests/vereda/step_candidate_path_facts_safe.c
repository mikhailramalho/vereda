// RUN: -m64 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// The step assumes and learns y == c at the header. The else path moves y
// to c + 2 before it restores y == c; its check needs the learned equality
// on the header's values, applied to y's new value.
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned c = 0;
  unsigned y = 0;
  unsigned count = 0;
  while (__VERIFIER_nondet_uint()) {
    if (__VERIFIER_nondet_uint()) {
      c = c + 1;
      y = y + 1;
    } else {
      y = y + 2;
      if (count >= 8 && y != c + 2)
        reach_error();
      y = y - 1;
      c = c + 1;
    }
    count = count + 1;
  }
  if (y != c)
    reach_error();
  return 0;
}
