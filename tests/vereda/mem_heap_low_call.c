// EXPECT: ^VERIFICATION FAILED$
// The numeric address can be observed through a pointer comparison after
// the allocation has crossed both a call and a memory slot.
#include <assert.h>
#include <stdlib.h>

static int *volatile slot;

static void allocate(void) {
  slot = malloc(sizeof *slot);
}

int main(void) {
  allocate();
  int *p = slot;
  assert(p != (int *)128);
  free(p);
}
