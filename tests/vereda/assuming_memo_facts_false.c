// The encoder keeps what it folded in data under the path's facts between
// instructions, down to the nodes of a value (a chain longer than one walk's
// budget here). The value read after the branch is open again: what the walk folded under the branch's fact must not reach it.
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 401
// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 401
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned g;
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), k = __VERIFIER_nondet_uint();
  if (k > 5)
    return 0;
  unsigned h = x;
  for (int i = 0; i < 400; i++)
    h = (h ^ k) * 3u;
  g = x > 100 ? 2u : 0u;
  unsigned in = 0;
  if (x < 10 && h != 0)
    in = g;
  unsigned out = g;
  if (out == 2)
    reach_error();
  return 0;
}
