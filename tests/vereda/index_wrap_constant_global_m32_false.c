// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*constant index outside array bounds
// index_wrap_constant_global_false at -m32: the index times 4 wraps modulo
// 2^32 to offset 4, which clang folds before Vereda sees it.
extern void __VERIFIER_assert(int);
int g[4] = {5, 5, 5, 5};
int main(void) { __VERIFIER_assert(g[0x40000001u] == 5); }
