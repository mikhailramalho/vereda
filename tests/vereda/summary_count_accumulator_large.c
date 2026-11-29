// A comparable performance fixture: both implementations finish, but only
// the summary avoids a million outer iterations. Keep ordinary unbounded BMC.
// RUN: --no-incremental-bmc
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long long s = 17;
  for (unsigned i = 0; i < 1000000; ++i)
    for (unsigned j = 0; j < 1000000; ++j)
      ++s;
  __VERIFIER_assert(s == 1000000000017ULL);
}
