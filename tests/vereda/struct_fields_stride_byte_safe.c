// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct entry { unsigned first; unsigned second; unsigned third; };
int main(void) {
  struct entry a[8];
  for (unsigned i = 0; i < 8; ++i) a[i].first = 0;
  unsigned i = __VERIFIER_nondet_uint() & 7;
  // Character access is valid at this unaligned byte address. Its overlap
  // with the integer observation must retain the existing byte fallback.
  unsigned char *p = (unsigned char *)&a[i].first;
  p[1] = 7;
  __VERIFIER_assert(a[i].first == 1792);
}
