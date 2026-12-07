// RUN: -m32 --dump-ir-too
// RUN: -m64 --dump-ir-too
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: getelementptr.*inbounds
// EXPECT-NOT: getelementptr.*nuw
// The initializer contains a constant-expression GEP, not a GEP instruction.
extern void __VERIFIER_assert(int);
int values[2];
int *selected = &values[2];
int *selections[2] = { values, &values[2] };
int main(void) {
  __VERIFIER_assert(selected == selections[1]);
  *selected = 7;
  return 0;
}
