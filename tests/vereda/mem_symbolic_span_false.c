// RUN: -m32 --unwind 17
// RUN: -m64 --unwind 17
// EXPECT: ^VERIFICATION FAILED$
// A later store with a different selector can alias the first one.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
typedef unsigned long long Word;
static Word a[128], b[128], c[128], d[128];

int main(void) {
  Word *table[] = {a, b, c, d};
  unsigned k = __VERIFIER_nondet_uint() & 3;
  unsigned other = __VERIFIER_nondet_uint() & 3;
  unsigned at = __VERIFIER_nondet_uint() & 63;
  table[k][at] = 1;
  table[other][at] = 2;
  __VERIFIER_assert(table[k][at] == 1);
}
