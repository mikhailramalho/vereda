// A definition with an internal-looking name remains an ordinary function.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
char *retained;
void __vereda_havoc(void *p) { retained = p; }
int main(void) {
  char bytes[8] = {42};
  __vereda_havoc(bytes);
  __VERIFIER_assert(retained == bytes);
  __VERIFIER_assert(bytes[0] == 42);
}
