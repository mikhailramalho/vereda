// RUN: --property-file %S/properties/unreach-call.prp -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An object holding a pointer returned by an unknown external function reaches
// exposed objects via ExposedSuperNode, but must not clobber unexposed locals (#2286).
#include <stdlib.h>
void reach_error(void) { abort(); }
extern void *ext_ptr(void);
extern void ext_expose(int *);
extern void ext_use(void **);
int main(void) {
  int exposed_obj = 0;
  int private_obj = 0;
  ext_expose(&exposed_obj);
  void *holder = ext_ptr();
  ext_use(&holder);
  if (private_obj != 0)
    reach_error();
  return 0;
}
