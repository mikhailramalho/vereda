// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
struct entry { int value; int next; };
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 0 || n > 6)
    return 0;
  struct entry a[n];
  a[n - 1].value = 1;
  while (a[n - 1].next == 0)
    a[n - 1].value = 1;
  return 0;
}
