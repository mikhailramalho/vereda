// RUN: --property termination
// EXPECT: Possible callback re-entry into handler via invoke
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: call to install
// EXPECT-NOT: Possible callback re-entry into main
// An earlier refusal must not hide a later possible callback cycle.
extern void install(void (*)(void));
extern void invoke(void);

// Both functions are retained, but only handler escapes to install.
__attribute__((used)) static void handler(void) { invoke(); }

__attribute__((used)) int main(void) {
  install(handler);
  handler();
}
