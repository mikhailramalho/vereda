// --ub-pointer-relation-check=false, as ESBMC's --no-pointer-relation-check,
// and --ub-pointer-check=false, as its --no-pointer-check, leave a comparison
// of pointers into two objects unchecked. So do the SV-COMP properties, of
// which none counts it.
// RUN: --ub-pointer-relation-check=false
// RUN: --ub-pointer-check=false
// RUN: --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: same-object
extern void __VERIFIER_assert(int);

int main(void) {
  int x, y;
  int lt = &x < &y;
  __VERIFIER_assert(lt || !lt);
  return 0;
}
