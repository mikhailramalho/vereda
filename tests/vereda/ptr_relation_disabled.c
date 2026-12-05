// --ub-pointer-relation-check=false, as ESBMC's --no-pointer-relation-check,
// and --ub-pointer-check=false, as its --no-pointer-check, leave a comparison
// of pointers into two objects unchecked. So do the SV-COMP properties, of
// which none counts it.
// RUN: --ub-pointer-relation-check=false
// RUN: --ub-pointer-check=false
// RUN: --property valid-memsafety
// RUN: --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: same-object
extern void __VERIFIER_assert(int);

int main(void) {
  int x, y;
  int lt = &x < &y;
  __VERIFIER_assert(lt || !lt);
  return 0;
}
