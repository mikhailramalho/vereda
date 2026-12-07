// RUN: -m32 --unwind 10
// RUN: -m64 --unwind 10
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The negative GEP offset -20 has residue 4 modulo 24 and writes half of d.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct S { long long d; int a, b, c, e; };
struct S s[8];
int main(void) {
  for (int i = 1; i < 8; i++)
    ((int *)&s[i].d)[-5] = 7;   // upper half of s[i-1].d (little-endian)
  unsigned k = __VERIFIER_nondet_uint() % 7;
  __VERIFIER_assert(s[k].d == (7LL << 32));
  return 0;
}
