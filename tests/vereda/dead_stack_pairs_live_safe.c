// RUN: --property-file %S/properties/unreach-call.prp -m32 --unwind 5
// RUN: --property-file %S/properties/unreach-call.prp -m64 --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Returned VLAs die on their allocation branch before the next call.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
#ifndef COUNT
#define COUNT 4
#endif
__attribute__((noinline)) static void call(unsigned n) {
  unsigned char a[n], b[n];
  a[0] = 1;
  b[0] = 2;
  unsigned long x = (unsigned long)a, y = (unsigned long)b;
  if ((x <= y && y - x < n) || (y <= x && x - y < n)) reach_error();
  if (a[0] != 1 || b[0] != 2) reach_error();
}
int main(void) {
  for (unsigned i = 0; i < COUNT; ++i)
    if (__VERIFIER_nondet_uint()) call(1 + (__VERIFIER_nondet_uint() & 7));
  return 0;
}
