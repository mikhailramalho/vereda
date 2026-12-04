// Disabling pointer checks preserves open-world call behavior.
// RUN: --ub-pointer-check=false
// EXPECT: no body for function __vereda_unknown_target
// EXPECT: ^VERIFICATION SUCCESSFUL$
int main(void) {
  int (*f)(void) = 0;
  f();
}
