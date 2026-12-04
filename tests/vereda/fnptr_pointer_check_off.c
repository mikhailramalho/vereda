// Disabling pointer checks preserves open-world call behavior.
// RUN: --ub-pointer-check=false
// EXPECT: call through a pointer to no function of the program at
// EXPECT: ^VERIFICATION SUCCESSFUL$
int main(void) {
  int (*f)(void) = 0;
  f();
}
