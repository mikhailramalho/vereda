// RUN: --unwind 2 -DCASE=1
// RUN: --unwind 2 -DCASE=2
// RUN: --unwind 2 -DCASE=3
// RUN: --unwind 2 -DCASE=4
// RUN: --unwind 2 -DCASE=5
// RUN: --unwind 2 -DCASE=6
// RUN: --unwind 2 -DCASE=7
// RUN: --unwind 2 -DCASE=8
// RUN: --unwind 2 -DCASE=9
// RUN: --unwind 2 -DCASE=10
// RUN: --unwind 2 -DCASE=11
// RUN: --unwind 2 -DCASE=12
// RUN: --unwind 2 -DCASE=13
// RUN: --unwind 2 -DCASE=14
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[\w+\.(heap-)?array-bounds-violated\.1\]
// POSIX makes the argv and envp of the exec functions arrays of pointers to
// strings ending with a null pointer (#1467). Cases 1 to 8 and 14 give an
// array with no null entry, so the call reads the pointer past its object;
// 9 to 13 an array whose entry points to s, which has no zero byte. The path
// does not exist, so natively each call fails.
#define _GNU_SOURCE
#include <spawn.h>
#include <stdlib.h>
#include <unistd.h>

int __VERIFIER_nondet_int(void);

static const char path[] = "/nonexistent-vereda";

int main(void) {
  char s[1] = {'#'};
  char *full[2] = {"x", "y"};
  char *bad[3] = {"x", s, 0};
  char *ok[2] = {"x", 0};
#if CASE == 1
  execv(path, full);
#elif CASE == 2
  execvp(path, full);
#elif CASE == 3
  execve(path, full, ok);
#elif CASE == 4
  execve(path, ok, full);
#elif CASE == 5
  // execle's environment comes after the null pointer ending its list.
  execle(path, "x", (char *)0, full);
#elif CASE == 6
  // The null entry is there on one path only.
  if (__VERIFIER_nondet_int())
    full[1] = 0;
  execv(path, full);
#elif CASE == 7
  execvpe(path, ok, full);
#elif CASE == 8
  pid_t pid;
  posix_spawn(&pid, path, 0, 0, full, ok);
#elif CASE == 9
  execv(path, bad);
#elif CASE == 10
  execvp(path, bad);
#elif CASE == 11
  execve(path, ok, bad);
#elif CASE == 12
  execle(path, "x", (char *)0, bad);
#elif CASE == 13
  fexecve(-1, bad, ok);
#else
  // Past the end of an allocation checked for null.
  char **heap = malloc(2 * sizeof *heap);
  if (!heap)
    return 0;
  heap[0] = "x";
  heap[1] = 0;
  execv(path, heap + 2);
#endif
  return 0;
}
