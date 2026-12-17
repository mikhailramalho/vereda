// RUN: --property termination
// EXPECT: Possible callback re-entry into handler via invoke
// EXPECT: ^VERIFICATION UNKNOWN: call to install
// EXPECT-NOT: Possible callback re-entry into main
// An earlier refusal must not hide a later possible callback cycle.
extern void install(void (*)(void));
extern void invoke(void);

static void handler(void) { invoke(); }

int main(void) {
  install(handler);
  handler();
}
