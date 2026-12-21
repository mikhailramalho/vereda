// RUN: --property-file %S/properties/unreach-call.prp -m64
// EXPECT: ^VERIFICATION FAILED$
// An object holding a pointer returned by an unknown external function must
// reach exposed objects through the ExposedSuperNode in Memory::pointers (#2286).
#include <stdlib.h>
void reach_error(void) { abort(); }
extern void *ext_ptr(void);
extern void ext_expose(int *);
extern void ext_use(void **);
int main(void) {
  int exposed_obj = 0;
  ext_expose(&exposed_obj);
  exposed_obj = 0;
  void *holder = ext_ptr();
  ext_use(&holder);
  if (exposed_obj != 0)
    reach_error();
  return 0;
}
