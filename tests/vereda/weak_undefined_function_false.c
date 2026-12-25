// Nothing defines f, so its address may be null.
// RUN: -m32 --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int f(int) __attribute__((weak));
int main(void) {
  if (f)
    f(1);
  else
    reach_error();
  return 0;
}
