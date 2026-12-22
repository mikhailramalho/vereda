// RUN: --property-file %S/properties/valid-memsafety.prp -m32 --unwind 5
// RUN: --property-file %S/properties/valid-memsafety.prp -m64 --unwind 5
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned char *saved;
__attribute__((noinline)) static void call(unsigned n) {
  unsigned char vla[n];
  unsigned char a[8];
  vla[0] = 1;
  a[0] = vla[0] + 6;
  saved = a;
}
int main(void) {
  for (unsigned i = 0; i < 4; ++i)
    if (__VERIFIER_nondet_uint()) call(1 + (__VERIFIER_nondet_uint() & 7));
  return saved ? *saved : 0;
}
