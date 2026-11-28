// --dump-ir-only exits before the walk, so it warns that bound flags do
// nothing, then prints the IR.
// RUN: --dump-ir-only --max-k-step 3 --unwind 2
// EXPECT: ^\[WARNING\] --unwind has no effect with --dump-ir-only, which exits before the walk$
// EXPECT: ^\[WARNING\] --max-k-step has no effect with --dump-ir-only, which exits before the walk$
// EXPECT: ^define .*@main\(
// EXPECT-NOT: VERIFICATION
int main(void) { return 0; }
