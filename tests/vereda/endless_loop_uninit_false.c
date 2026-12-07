// An endless loop that reads an uninitialised local holds a walker check
// with no edge out of the loop, so it must not end the paths into it.
// RUN: --unwind 8 --ub-uninit-check -m64
// RUN: --unwind 8 --ub-uninit-check -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*uninitialised-variable
volatile int sink;
int main(void) {
  int x;
  for (;;)
    if (x)
      sink = 1;
}
