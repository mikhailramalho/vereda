// Copying a whole struct through a misaligned pointer reads or writes a
// misaligned struct (C17 6.3.2.3p7). Clang makes the copy a memcpy that
// claims the struct's alignment on both sides (#2599).
// RUN: --ub-alignment-check
// RUN: --ub-alignment-check -m32
// RUN: --ub-alignment-check -DWRITE
// RUN: --ub-alignment-check -DWRITE -m32
// EXPECT: ^  dereference failure: Incorrect alignment when accessing data object$
// EXPECT: ^VERIFICATION FAILED$
struct S { int a; int b; };
unsigned __VERIFIER_nondet_uint(void);
void __VERIFIER_assume(int);
int main(void) {
  _Alignas(8) char buf[32] = {0};
  unsigned i = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i <= 8);
  struct S *p = (struct S *)(buf + i);
  struct S s = {1, 2};
#ifdef WRITE
  *p = s;
#else
  s = *p;
#endif
  return s.a;
}
