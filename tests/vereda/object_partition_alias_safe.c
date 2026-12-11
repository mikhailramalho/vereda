// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A join can partition different objects on its sides. A pointer loaded
// from an indexed table must subsequently update whichever object it names.
extern unsigned __VERIFIER_nondet_uint(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void __VERIFIER_error(void);
#ifdef NATIVE
unsigned __VERIFIER_nondet_uint(void) { return 0; }
_Bool __VERIFIER_nondet_bool(void) { return 1; }
void __VERIFIER_error(void) { __builtin_trap(); }
#endif
void reach_error(void) { __VERIFIER_error(); }

static unsigned char a[4], b[4];
int main(void) {
  unsigned pick = __VERIFIER_nondet_uint() & 1;
  unsigned at = __VERIFIER_nondet_uint() & 3;
  _Bool side = __VERIFIER_nondet_bool();
  unsigned char *table[2] = {a, b};
  unsigned char *p = table[pick];
  if (side)
    a[at] = 11;
  else
    b[at] = 22;
  p[0] = 33;
  if (a[0] != (pick == 0 ? 33 : side && at == 0 ? 11 : 0))
    reach_error();
  if (b[0] != (pick == 1 ? 33 : !side && at == 0 ? 22 : 0))
    reach_error();
  return 0;
}
