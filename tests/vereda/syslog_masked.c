// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=1
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=2
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=3
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=4
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=5
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=6
// RUN: --property-file %S/properties/valid-memsafety.prp -DCASE=7
// EXPECT: ^VERIFICATION SUCCESSFUL$
// glibc's syslog returns before reading its format when setlogmask's mask
// excludes the priority, so a masked call with a bad format is safe.
#include <syslog.h>
#include <stdarg.h>
// Natively the format is an address glibc faults on if it reads it.
#ifdef NATIVE
#define BAD ((char *)1)
int __VERIFIER_nondet_int(void) { return LOG_USER | LOG_DEBUG; }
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
  syslog(LOG_DEBUG, BAD);
#elif CASE == 2
  syslog(LOG_USER | LOG_DEBUG, BAD);
#elif CASE == 3
  setlogmask(0); // Querying the mask must not enable LOG_DEBUG.
  openlog("vereda", 0, LOG_USER);
  syslog(LOG_DEBUG, BAD);
#elif CASE == 4
  setlogmask(LOG_UPTO(LOG_WARNING));
  syslog(LOG_NOTICE, BAD);
#elif CASE == 5
  vlog(LOG_USER | LOG_DEBUG, BAD);
#elif CASE == 6
  // A masked call neither stores through %n nor reads through %s.
  syslog(LOG_DEBUG, "%n", (int *)1);
  syslog(LOG_DEBUG, "%s", BAD);
  syslog(LOG_DEBUG, "%s"); // Even a missing argument is never read.
#elif CASE == 7
  // A nonzero mask with no priority bits disables every priority.
  setlogmask(1 << 8);
  syslog(__VERIFIER_nondet_int(), BAD);
#endif
  return 0;
}
