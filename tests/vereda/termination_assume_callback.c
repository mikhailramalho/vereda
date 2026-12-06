// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: ^UNKNOWN$
extern void __VERIFIER_assume(int);
extern void unknown(void (*)(void));
void callback(void) {
  for (;;) {
  }
}
int main(void) {
  unknown(callback);
  __VERIFIER_assume(0);
  for (;;) {
  }
}
