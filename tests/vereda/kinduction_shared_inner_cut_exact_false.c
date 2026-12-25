// RUN: -m32 --k-induction --max-k-step 16 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 16 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: division abstraction SAT; solving exact step\n\[PROGRESS\] Checking base bound k = 8 between inductive retries
// The base takes the turns it was owed before the last step's exact division
// query, not after it.
extern void __VERIFIER_error(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
extern unsigned __VERIFIER_nondet_uint(void);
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
  unsigned d = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < N; ++i, ++count)
    fill(a[i].bytes, 4);
  if (d && (count * 1000u) / d == 7)
    __VERIFIER_error();
  for (unsigned i = 0; i < N; ++i, ++count)
    fill(b[i].bytes, 4);
  for (unsigned i = 0; i < N; ++i, ++count)
    fill(c[i].bytes, 4);
}
