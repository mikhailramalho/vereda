// The witness records the guard of each loop header the base walk reaches.
// At bound 1 the second inner loop is never entered, and its header's empty
// arrival list was read as a guard: the resumed walk then crashed (#1229).
// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void abort(void);
void reach_error(void) { abort(); }
extern unsigned __VERIFIER_nondet_uint(void);
unsigned value;
int main(void) {
  unsigned c0 = 4, c1 = 4, c2 = 4, c3 = 4;
  while (__VERIFIER_nondet_uint()) {
    for (unsigned j = 0; j < 100; ++j)
      value += 2;
    for (unsigned j = 0; j < 100; ++j)
      value += 4;
    if ((c0 & 1) != 0)
      reach_error();
    c0 = c1;
    c1 = c2;
    c2 = c3;
    c3 = __VERIFIER_nondet_uint() & ~1u;
  }
}
