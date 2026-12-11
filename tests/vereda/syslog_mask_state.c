// RUN: --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// setlogmask returns the mask before it, a zero mask and openlog leave the
// mask alone, and a syslog whose priority the mask excludes stores no %n.
#include <assert.h>
#include <syslog.h>
#ifdef NATIVE
#ifndef TEST_PRIORITY
#define TEST_PRIORITY LOG_DEBUG
#endif
int __VERIFIER_nondet_int(void) { return TEST_PRIORITY; }
#else
int __VERIFIER_nondet_int(void);
#endif

int main(void) {
  assert(setlogmask(LOG_MASK(LOG_ERR)) == LOG_UPTO(LOG_DEBUG));
  assert(setlogmask(0) == LOG_MASK(LOG_ERR));
  openlog("vereda", 0, LOG_USER);
  assert(setlogmask(LOG_UPTO(LOG_WARNING)) == LOG_MASK(LOG_ERR));
  assert(setlogmask(0) == LOG_UPTO(LOG_WARNING));
  int n = -1;
  syslog(LOG_USER | LOG_ERR, "abc%n", &n);
  assert(n == 3);
  syslog(LOG_USER | LOG_DEBUG, "more%n", &n);
  assert(n == 3);
  setlogmask(LOG_MASK(LOG_ERR));
  int priority = __VERIFIER_nondet_int() & 7;
  n = 17;
  syslog(LOG_USER | priority, "abc%n", &n);
  assert(n == (priority == LOG_ERR ? 3 : 17));
  return 0;
}
