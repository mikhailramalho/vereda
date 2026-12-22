// RUN: -m64 --property unreach-call
// RUN: -m32 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each copy reads a string loaded before its destination is allocated, so
// the destination is not among the objects the read may reach and the
// summarised copy needs no overlap query (walk time grew with C and M).
#include <stdlib.h>
extern void __VERIFIER_assume(int);
extern unsigned __VERIFIER_nondet_uint(void);
extern char __VERIFIER_nondet_char(void);
#define M 4
#define C 8
char *keep;
int main(void) {
  unsigned argc = __VERIFIER_nondet_uint();
  __VERIFIER_assume(argc >= 1 && argc <= M);
  char **argv = malloc((argc + 1) * sizeof(char *));
  if (!argv)
    return 0;
  argv[argc] = 0;
  for (unsigned i = 0; i < argc; ++i) {
    argv[i] = malloc(11);
    if (!argv[i])
      return 0;
    for (int j = 0; j < 10; ++j)
      argv[i][j] = __VERIFIER_nondet_char();
    argv[i][10] = 0;
  }
  for (int c = 0; c < C; ++c) {
    unsigned idx = __VERIFIER_nondet_uint();
    __VERIFIER_assume(idx < argc);
    char *p = argv[idx];
    unsigned n = __VERIFIER_nondet_uint();
    __VERIFIER_assume(n <= 10);
    char *d = malloc(n + 1);
    if (!d)
      return 0;
    for (unsigned i = 0; i < n; ++i)
      d[i] = p[i];
    keep = d;
  }
  return 0;
}
