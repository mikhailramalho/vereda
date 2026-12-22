// RUN: -m32 --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
static unsigned long length(char *s, int stop) {
  unsigned long i = 0;
  while (s[i] && s[i] != stop)
    ++i;
  return i;
}
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1)
    return 0;
  char *s = __builtin_alloca(n);
  s[n - 1] = 0;
  return length(s, __VERIFIER_nondet_int());
}
