// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
// Both components must be evaluated at the same visit, even after wrap.
int main(void) {
  unsigned i = 1;
  unsigned long long j = 0;
  for (;;) {
    if (i != (unsigned)(j * 3 + 1))
      reach_error();
    i += 3;
    ++j;
  }
}
