// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A guarded argument count bounds the runtime array even with a variable start.
#include <unistd.h>
int main(int argc, char **argv) {
  if (argc <= 4)
    execv("/nonexistent-vereda", argv + (argc > 2 ? 2 : 1));
  return 0;
}
