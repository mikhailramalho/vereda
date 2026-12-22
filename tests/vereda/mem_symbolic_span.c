// RUN: -m32 --unwind 17
// RUN: -m64 --unwind 17
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each write through a symbolic table entry updates just that array.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
typedef unsigned long long Word;
static Word a[128], b[128], c[128], d[128];

int main(void) {
  Word *table[] = {a, b, c, d};
  unsigned k = __VERIFIER_nondet_uint() & 3;
  unsigned at = __VERIFIER_nondet_uint() & 63;
  Word x = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 16; ++i) {
    table[k][at + i] = x + i;
    __VERIFIER_assert(table[k][at + i] == x + i);
  }
  __VERIFIER_assert(table[k ^ 1][at] == 0);
}
