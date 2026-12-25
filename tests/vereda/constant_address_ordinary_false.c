// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// An object may lie at a constant address outside the first and last pages.
extern void abort(void);
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }
static int private, *slot = &private;
int main(void) {
  if (slot != (int *)0x10000)
    return 0;
  while (__VERIFIER_nondet_int())
    *(int *)0x10000 = 1;
  if (private)
    reach_error();
  return 0;
}
