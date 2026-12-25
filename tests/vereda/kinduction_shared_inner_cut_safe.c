// RUN: -m32 --k-induction --max-k-step 16 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 16 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1\b
// EXPECT: Checking base bound k = 2 between inductive retries
// EXPECT-NOT: Checking base bound k = 4 between inductive retries
// The three loops of main each meet fill's loop in their step. The base advances
// for the first; once a transition for that loop has closed a step, the same
// loop reached from another header is no new cut and the base stays put.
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
  if (count > 3 * N)
    __VERIFIER_error();
}
