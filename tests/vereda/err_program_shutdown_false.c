// RUN: -m32 -DKIND=4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DKIND=4 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DKIND=0 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DKIND=0 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DKIND=1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DKIND=1 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DKIND=2 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DKIND=2 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DKIND=3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DKIND=3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The library diagnostic must bypass the program definitions. The
// destructor reaches the error only after the registered handler runs.
#include <stdlib.h>
#include <err.h>
#include <stdarg.h>
extern void reach_error(void);
static int done;
static void handler(void) { done = 1; }
__attribute__((destructor)) static void d(void) {
  if (done)
    reach_error();
}
void warn(const char *fmt, ...) {}
void warnx(const char *fmt, ...) {}
void vwarn(const char *fmt, va_list ap) {}
void vwarnx(const char *fmt, va_list ap) {}
static void fail(int dummy, ...) {
  va_list ap;
  va_start(ap, dummy);
#if KIND == 0
  err(1, "bye");
#elif KIND == 1
  errx(1, "bye");
#elif KIND == 2
  verr(1, "bye", ap);
#elif KIND == 3
  verrx(1, "bye", ap);
#else
  void (*volatile f)(int, const char *, ...) = errx;
  f(1, "bye");
#endif
  va_end(ap);
}
int main(void) {
  atexit(handler);
  fail(0);
}
