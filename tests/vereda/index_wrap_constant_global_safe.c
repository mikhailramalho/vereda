// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of index_wrap_constant_global_false. The product is unsigned
// arithmetic, which wraps by definition (C17 6.2.5p9), to 4: clang gives
// both reads the IR of that program's g[0x4000000000000001UL].
extern void __VERIFIER_assert(int);
int g[4] = {5, 5, 5, 5};
int main(void) {
  __VERIFIER_assert(g[1] == 5);
  __VERIFIER_assert(*(int *)((char *)g + (1UL << (sizeof(long) * 8 - 2)) * 4 + 4) == 5);
}
