// RUN: --unwind 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
void __VERIFIER_assert(int c) { if (!c) { reach_error(); } }
int a[100001];
int dbg = 0;
int main(void) {
  for (int i = 0; i < 100000; ++i) {
    if (dbg) { a[i] = 0; a[i + 1] = 0; } else a[i] = i;
  }
  __VERIFIER_assert(a[77777] == 77777);
  return 0;
}
