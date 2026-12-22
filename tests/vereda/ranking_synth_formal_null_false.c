// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Dropping a null argument would lose the only infinite execution.
extern int __VERIFIER_nondet_int(void);
void drain(unsigned *p) {
  for (;;) {
    if (p) {
      if (!*p)
        break;
      --*p;
    }
  }
}
int main(void) {
  unsigned a = 100;
  drain(__VERIFIER_nondet_int() ? 0 : &a);
  return 0;
}
