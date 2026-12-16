// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*constant index outside array bounds
// A constant index into a global wraps (C17 6.5.6p8), but clang folds the
// subscript into getelementptr inbounds nuw (i8, ptr @g, i64 4), the IR of
// g[1], before Vereda sees it (docs/survey/2026-12-11-constant-index-wrap.md).
extern void __VERIFIER_assert(int);
int g[4] = {5, 5, 5, 5};
int main(void) { __VERIFIER_assert(g[0x4000000000000001UL] == 5); }
