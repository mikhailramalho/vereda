// Non-capture does not make the helper pure: it still changes the bytes.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
extern void __vereda_havoc(void *);
extern void __VERIFIER_assert(int);
int main(void) {
  char bytes[8] = {42};
  __vereda_havoc(bytes);
  __VERIFIER_assert(bytes[0] == 42);
}
