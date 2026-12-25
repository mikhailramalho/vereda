// RUN: -m32 --k-induction --max-k-step 16 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 16 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// The same cuts must not keep the base from the failure after the third loop.
extern void __VERIFIER_error(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
#define N 6
struct entry {
  unsigned char bytes[4];
};
struct entry a[N], b[N], c[N];
unsigned count;
__attribute__((noinline)) void fill(unsigned char *p, unsigned n) {
  for (unsigned i = 0; i < n; ++i)
    p[i] = __VERIFIER_nondet_uchar();
}
int main(void) {
  for (unsigned i = 0; i < N; ++i, ++count)
    fill(a[i].bytes, 4);
  for (unsigned i = 0; i < N; ++i, ++count)
    fill(b[i].bytes, 4);
  for (unsigned i = 0; i < N; ++i, ++count)
    fill(c[i].bytes, 4);
  if (count == 3 * N)
    __VERIFIER_error();
}
