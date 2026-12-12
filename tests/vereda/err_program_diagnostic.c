// RUN: -m32 -DKIND=0 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DKIND=0 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DKIND=1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DKIND=1 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DKIND=2 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DKIND=2 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DKIND=3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DKIND=3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <err.h>
#include <stdarg.h>
extern void reach_error(void);
void warn(const char *fmt, ...) { reach_error(); }
void warnx(const char *fmt, ...) { reach_error(); }
void vwarn(const char *fmt, va_list ap) { reach_error(); }
void vwarnx(const char *fmt, va_list ap) { reach_error(); }
static void fail(int dummy, ...) {
  va_list ap;
  va_start(ap, dummy);
#if KIND == 0
  err(1, "bye");
#elif KIND == 1
  errx(1, "bye");
#elif KIND == 2
  verr(1, "bye", ap);
#else
  verrx(1, "bye", ap);
#endif
  va_end(ap);
}
int main(void) { fail(0); return 0; }
