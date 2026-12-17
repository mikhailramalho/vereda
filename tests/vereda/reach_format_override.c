// RUN: --property unreach-call --k-induction
// EXPECT: ^VERIFICATION FAILED$
#include <stdarg.h>
#include <stdio.h>

extern void reach_error(void);

int vsnprintf(char *buf, size_t size, const char *format, va_list ap) {
  reach_error();
  return 0;
}

int main(void) {
  char buf[16];
  extern int __VERIFIER_nondet_int(void);
  return snprintf(buf, sizeof buf, "%d", __VERIFIER_nondet_int());
}
