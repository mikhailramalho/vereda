// A callee's pointer locals must not discard the caller's heap names.
// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// RUN: -m32 --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: (?s)  local_copy = local;.*  local_copy = local;.*  local_copy = local;.*  copy = holder;
// EXPECT: ^  copy = holder;$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
void reach_error(void) { exit(1); }
static void callee(int depth) {
  int *local = malloc(sizeof *local);
  if (depth) callee(depth - 1);
  int *local_copy = local;
  if (!local_copy) return;
}
int main(void) {
  int *p = malloc(sizeof *p);
  if (!p) return 0;
  int *holder = p;
  callee(1);
  callee(0);
  int *copy = holder;
  if (copy == p) reach_error();
  return 0;
}
