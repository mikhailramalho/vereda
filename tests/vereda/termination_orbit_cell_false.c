// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^(FALSE_TERMINATION|UNKNOWN)$
// EXPECT-NOT: ^TRUE$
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
