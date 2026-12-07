// RUN: -m32 --no-summarize-array-loops
// RUN: -m64 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct entry { unsigned first; unsigned last; unsigned char padding[120]; };
int main(void) {
  struct entry a[256];
  for (unsigned i = 0; i < 256; ++i) {
    a[i].first = i % 7;
    a[i].last = 3 * i;
  }
  unsigned i = __VERIFIER_nondet_uint() & 255;
  __VERIFIER_assert(a[i].first == i % 7);
  __VERIFIER_assert(a[i].last == 3 * i);
  a[i].last = 42;
  __VERIFIER_assert(a[i].first == i % 7);
  __VERIFIER_assert(a[i].last == 42);
}
