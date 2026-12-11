// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=1
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=2
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=3
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=4
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=5
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=6
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=7
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=8
// EXPECT: ^(FALSE_DEREF|VERIFICATION FAILED)$
// EXPECT: \[\w+\.array-bounds-violated\.1\]
// EXPECT: dereference failure: array bounds violated
// A syslog whose priority setlogmask's mask allows reads its format, so a
// bad format fails as it does without setlogmask.
#include <syslog.h>
#include <stdarg.h>
// Natively the format is an address glibc faults on if it reads it.
#ifdef NATIVE
#define BAD ((char *)1)
int __VERIFIER_nondet_int(void) { return LOG_USER | LOG_ERR; }
#else
static char bad[1] = {'#'};
#define BAD bad
int __VERIFIER_nondet_int(void);
#endif

static void vlog(int priority, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  vsyslog(priority, f, ap);
  va_end(ap);
}

int main(void) {
  setlogmask(LOG_MASK(LOG_ERR));
#if CASE == 1
  syslog(LOG_ERR, BAD);
#elif CASE == 2
  syslog(LOG_USER | LOG_ERR, BAD);
#elif CASE == 3
  setlogmask(LOG_UPTO(LOG_WARNING));
  syslog(LOG_WARNING, BAD);
#elif CASE == 4
  setlogmask(LOG_UPTO(LOG_WARNING));
  setlogmask(0);
  syslog(LOG_ERR, BAD);
#elif CASE == 5
  vlog(LOG_USER | LOG_ERR, BAD);
#elif CASE == 6
  syslog(__VERIFIER_nondet_int(), BAD);
#elif CASE == 7
  syslog(LOG_ERR, "%s", BAD);
#elif CASE == 8
  syslog(LOG_ERR, "%n", (int *)BAD);
#endif
  return 0;
}
