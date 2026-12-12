// RUN: -m64 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The twin of step_candidate_path_facts_safe.c: y == c, learned for the
// header's values, says nothing of y once the else path has moved it, so
// its check fails when count reaches 8.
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
      if (count >= 8 && y != c)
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
