// An undefined weak symbol used without a test of its address.
// RUN: --unwind 1
// EXPECT: dereference failure: NULL pointer
// EXPECT: ^VERIFICATION FAILED$
extern int w __attribute__((weak));
int main(void) {
  w = 1;
  return 0;
}
