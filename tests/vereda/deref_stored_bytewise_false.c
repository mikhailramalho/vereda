// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
extern int __VERIFIER_nondet_int(void);
int *g;
int main(void) {
  int x = 0;
  int *local = __VERIFIER_nondet_int() ? (int *)0xB000 : &x;
  unsigned char *d = (unsigned char *)&g, *o = (unsigned char *)&local;
  for (unsigned i = 0; i < sizeof g; i++) d[i] = o[i];
  return g != &x ? *g : 0;
}
