// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.assertion\.1\]
// Multi-property evaluation continues after an invalid pointer relation, so
// the later assertion must still see every address order.
#ifdef VEREDA_NATIVE
void __VERIFIER_assert(int condition) { if (!condition) __builtin_abort(); }
#else
extern void __VERIFIER_assert(int);
#endif
int a, b, c;
int main(void) {
  __VERIFIER_assert(!(&c < &b && &b < &a));
  return 0;
}
