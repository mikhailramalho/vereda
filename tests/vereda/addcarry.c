// llvm.x86.addcarry.32 and .64 give a + b + carry in, any nonzero carry in
// counting as 1, and the carry out of that sum (#760).
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned long long __VERIFIER_nondet_ulonglong(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned char cin = __VERIFIER_nondet_uchar();
  unsigned c = cin != 0;

  unsigned x = __VERIFIER_nondet_uint(), s;
  unsigned char co = __builtin_ia32_addcarryx_u32(cin, x, 5, &s);
  unsigned long long wide = (unsigned long long)x + 5 + c;
  __VERIFIER_assert(s == (unsigned)wide);
  __VERIFIER_assert(co == (wide >> 32));
  if (x == 0xFFFFFFFAu)
    __VERIFIER_assert(co == c && s == (c ? 0 : 0xFFFFFFFFu));

  unsigned long long y = __VERIFIER_nondet_ulonglong(), t;
  unsigned char co64 = __builtin_ia32_addcarryx_u64(cin, y, 5, &t);
  __VERIFIER_assert(t == y + 5 + c);
  __VERIFIER_assert(co64 == (y > 0xFFFFFFFFFFFFFFFAull - c));
  if (y == 0xFFFFFFFFFFFFFFFAull)
    __VERIFIER_assert(co64 == c && t == (c ? 0 : 0xFFFFFFFFFFFFFFFFull));
  return 0;
}
