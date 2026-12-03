// The sum includes the carry in, so it is x + 5 only when the carry in is 0
// (#760).
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned char cin = __VERIFIER_nondet_uchar();
  unsigned x = __VERIFIER_nondet_uint(), s;
  __builtin_ia32_addcarryx_u32(cin, x, 5, &s);
  __VERIFIER_assert(s == x + 5);
  return 0;
}
