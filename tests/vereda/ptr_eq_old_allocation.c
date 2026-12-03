// RUN: --unwind 71
// EXPECT: ^\[INFO\] Walk time: .*\(0 checks,
// EXPECT: ^VERIFICATION SUCCESSFUL$
// #790: !head is !malloc_succeeds#1, an allocation 70 guard literals back,
// past what the guard's conjunct scan reaches. The path facts know it
// holds, so the pointer comparison folds to false under them and the
// reach_error branch is never walked (no check is made for it).
#include <stdlib.h>
extern void reach_error(void);
int main(void) {
  int *head = 0;
  for (int i = 0; i < 70; ++i) {
    int *q = malloc(sizeof(int));
    if (!q)
      exit(1);
    if (!head)
      head = q;
  }
  if (!head)
    reach_error();
  return 0;
}
