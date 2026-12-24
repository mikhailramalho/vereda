// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[\w+\.array-bounds-violated
// An envp starting on the null slot is valid. Starting one slot later
// must still check the first read, even though the suffix has no room.
#include <unistd.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char *args[] = {"x", 0};
  char *env[] = {"a=b", 0};
  unsigned i = 1 + (__VERIFIER_nondet_uint() & 1);
  execve("/nonexistent-vereda", args, env + i);
  return 0;
}
