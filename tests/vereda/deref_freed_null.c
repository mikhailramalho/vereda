// The null check still runs once per pointer: the write through p fails
// where malloc returned null; the reads after it, which need p not null,
// get no null check of their own but still a liveness one, and the read
// after the free fails where malloc succeeded.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 15  dereference failure: NULL pointer$
// EXPECT-NOT: null-pointer-dereference\.2
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.1\]  line 18  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

int main(void) {
  int *p = malloc(sizeof(int));
  *p = 1;
  int r = *p;
  free(p);
  return r + *p;
}
