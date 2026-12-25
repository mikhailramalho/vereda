// RUN: -m32
// RUN: -m64
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A loop whose only effect is what the library runs is not skipped.
#include <search.h>
extern void reach_error(void);
static int compare(const void *a, const void *b) {
  reach_error();
  return 0;
}
int main(void) {
  static int keys[1000];
  static void *root;
  for (int i = 0; i < 1000; i++)
    tsearch(&keys[i], &root, compare);
  return 0;
}
