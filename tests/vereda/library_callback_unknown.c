// RUN: -m32
// RUN: -m64
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --property termination
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: may (run|call) a function
// ftw calls the function of the program it is given, here read from a table.
// Natively the handler fails, so ignoring it would be a wrong answer.
#include <ftw.h>
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int ready;
static int check(const char *path, const struct stat *s, int flag) {
  if (ready)
    reach_error();
  return 0;
}
static int (*table[2])(const char *, const struct stat *, int) = {check, check};
int main(void) {
  ready = 1;
  ftw("/tmp", table[__VERIFIER_nondet_int() & 1], 1);
  return 0;
}
