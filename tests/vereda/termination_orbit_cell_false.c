// RUN: -m32 --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 --termination --prune-const-writes
// EXPECT: ^(FAILED CHECK: non-termination|(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding))$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
int *slot;
static void dec(void) { --*slot; }
int main(void) {
  int x;
  slot = &x;
  *slot = __VERIFIER_nondet_int();
  while (*slot > 0)
    if (__VERIFIER_nondet_int())
      dec();
}
