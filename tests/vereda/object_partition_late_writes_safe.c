// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --max-k-step 1
// RUN: -m32 -DWIDTH=2048 --property-file %S/properties/unreach-call.prp --max-k-step 1
// RUN: -m64 -DWIDTH=2048 --property-file %S/properties/unreach-call.prp --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Known-object symbolic-offset writes precede a table-selected destination.
// Later byte and range writes must update any cells already partitioned.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
#ifdef NATIVE
unsigned __VERIFIER_nondet_uint(void) { return 1; }
void __VERIFIER_error(void) { __builtin_trap(); }
#endif
void reach_error(void) { __VERIFIER_error(); }
#ifndef WIDTH
#define WIDTH 8
#endif
static unsigned char a[WIDTH], b[WIDTH], source[WIDTH];

int main(void) {
  unsigned at = __VERIFIER_nondet_uint() & 3;
  unsigned pick = __VERIFIER_nondet_uint() & 1;
  unsigned n = (WIDTH >= 1024 ? 1024 : 4) + (__VERIFIER_nondet_uint() & 3);
  unsigned char *table[2] = {a, b};
  a[at] = 11;
  b[at] = 22;
  unsigned char *p = table[pick];
  p[0] = 33;
  if (a[0] != (pick == 0 ? 33 : at == 0 ? 11 : 0) ||
      b[0] != (pick == 1 ? 33 : at == 0 ? 22 : 0))
    reach_error();
  __builtin_memset(p, 37, n);
  if (a[0] != (pick == 0 ? 37 : at == 0 ? 11 : 0) ||
      b[0] != (pick == 1 ? 37 : at == 0 ? 22 : 0))
    reach_error();
  __builtin_memset(source, 42, WIDTH);
  __builtin_memcpy(p, source, n);
  if (a[0] != (pick == 0 ? 42 : at == 0 ? 11 : 0) ||
      b[0] != (pick == 1 ? 42 : at == 0 ? 22 : 0) ||
      p[n - 1] != 42 || a[n] != 0 || b[n] != 0)
    reach_error();
  return 0;
}
