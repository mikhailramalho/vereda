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
#include <err.h>
#include <stdarg.h>
extern void reach_error(void);
__attribute__((destructor)) static void d(void) { reach_error(); }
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
int main(void) { fail(0); return 0; }
