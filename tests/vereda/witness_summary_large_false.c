// RUN: --unwind 1 --property unreach-call --witness -
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned data[1000000];
int main(void) {
  for (unsigned i = 0; i < 1000000; ++i)
    data[i] = __VERIFIER_nondet_uint();
  if (data[500000] == 77)
    reach_error();
  return 0;
}
