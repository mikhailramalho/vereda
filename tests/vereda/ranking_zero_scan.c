// RUN: -m32 --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <alloca.h>
extern int __VERIFIER_nondet_int(void);
extern char __VERIFIER_nondet_char(void);
void scan(char *p, char *out) {
  while (*p == 32) ++p;
  while (*p < 58 && *p > 48) *out++ = *p++;
}
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1) return 0;
  char *s = alloca(n), *dest = alloca(n);
  for (int i = 0; i < n - 1; ++i)
    s[i] = __VERIFIER_nondet_char();
  s[n - 1] = 0;
  scan(s, dest);
}
