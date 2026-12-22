// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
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
