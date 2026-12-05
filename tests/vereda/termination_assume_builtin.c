// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: ^UNKNOWN$
int main(void) {
  __builtin_assume(0);
  for (;;) {
  }
}
