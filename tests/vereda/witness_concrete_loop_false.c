// Concrete loop conditions need no branching waypoints before the violation.
// RUN: --incremental-bmc --unlimited-k-steps --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: type: "target"
// EXPECT-NOT: type: "branching"
extern void reach_error(void);
int main(void) {
  unsigned x = 0, z = 50000;
  while (x < 100000) {
    if (x >= 50000)
      --z;
    ++x;
  }
  if (z == 0)
    reach_error();
  return 0;
}
