// RUN: -m32 -DCALLBACK=0 --max-k-step 2
// RUN: -m64 -DCALLBACK=0 --max-k-step 2
// RUN: -m32 -DCALLBACK=1 --max-k-step 2
// RUN: -m64 -DCALLBACK=1 --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: Explicit-state search exhausted
// Startup and shutdown callbacks are now walked, so their errors are reachable.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
#if CALLBACK == 0
__attribute__((constructor))
#else
__attribute__((destructor))
#endif
static void startup(void) { __VERIFIER_error(); }
int main(void) {
  int state = 0;
  for (;;) {
    int input = __VERIFIER_nondet_int();
    if (input != 7 && input != 9) return 0;
    if (state != 0 && state != 4) __VERIFIER_error();
    if (input == 7) state = 4; else state = 0;
  }
}
