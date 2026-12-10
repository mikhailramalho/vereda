// A bound on the first term of a sum of 400: a range walk under the path's
// facts stops after 256 terms and takes the rest as on every path (#1233),
// but the ranges earlier queries found under the same facts are kept, so the
// last comparison still folds (#1258).
// RUN: -m32 --unwind 401 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 401 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Walk time: .*\(0 checks,
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void abort(void);
void reach_error(void) { abort(); }

int main(void) {
  unsigned s = __VERIFIER_nondet_uchar();
  if (s > 3)
    return 0;
  for (int i = 0; i < 400; i++) {
    s += __VERIFIER_nondet_uchar() & 1;
    if (s == 12345u)
      return 1;
  }
  if (s > 403)
    reach_error();
  return 0;
}
