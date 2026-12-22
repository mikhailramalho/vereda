// RUN: -m32 --unwind 2 --termination --prune-const-writes
// RUN: -m64 --unwind 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A dominating input guard bounds every re-entry. An assertion helper
// exits via the real abort and excludes zero on every continuing edge.
extern int __VERIFIER_nondet_int();
extern void abort(void);
static void check(int condition) {
  if (!condition)
    abort();
}
int main(int argc, char **argv) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 50000)
    return 0;
  while (n > 1) {
    int i = __VERIFIER_nondet_int();
    while (i < 10000) {
      check(i > 0);
      i *= 2;
    }
    --n;
  }
}
