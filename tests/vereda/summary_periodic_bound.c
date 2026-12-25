// RUN: -m32 --property unreach-call --unwind 2 --no-unwinding-assertions
// RUN: -m64 --property unreach-call --unwind 2 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Summarised
extern void reach_error(void);
// An explicit bound must exclude the late target.
int main(void) {
  unsigned i = 0;
  for (;;)
    if (++i == 100000)
      reach_error();
}
