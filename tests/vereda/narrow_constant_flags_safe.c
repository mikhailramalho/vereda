// RUN: -m32 --dump-ir-too
// RUN: -m64 --dump-ir-too
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: getelementptr.*inbounds
// EXPECT-NOT: getelementptr.*nuw
// The initializer contains a constant-expression GEP, not a GEP instruction.
extern void __VERIFIER_assert(int);
int values[2];
int *selected = &values[1];
int *selections[2] = { values, &values[1] };
int main(void) {
  __VERIFIER_assert(selected == selections[1]);
  *selected = 7;
  __VERIFIER_assert(values[1] == 7);
  return 0;
}
