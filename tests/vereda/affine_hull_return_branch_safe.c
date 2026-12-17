// Branch returns must stay correlated with the updated cell.
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 3 -DMERGE --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned x;
__attribute__((noinline)) static unsigned advance(void) {
#ifdef MERGE
  unsigned result;
  if (__VERIFIER_nondet_uint()) { x += 2; result = 6; }
  else { x += 4; result = 12; }
  return result;
#else
  if (__VERIFIER_nondet_uint()) { x += 2; return 6; }
  x += 4;
  return 12;
#endif
}
int main(void) {
  unsigned y = 0;
  while (__VERIFIER_nondet_uint()) y += advance();
  if (y != 3 * x) reach_error();
  return 0;
}
