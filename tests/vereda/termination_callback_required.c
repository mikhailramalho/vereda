// RUN: --property termination --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: call to __vereda_unknown_target
// EXPECT-NOT: ^VERIFICATION FAILED$
// The only back edge goes through the call. Skipping its effects could
// invent a cycle when the callback clears the flag.
extern int __VERIFIER_nondet_int(void);
extern void (*external)(void (*)(void));
static int again = 1;
static void done(void) { again = 0; }
int main(void) {
  while (again)
    external(done);
}
