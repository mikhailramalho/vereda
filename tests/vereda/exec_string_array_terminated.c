// RUN: --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The calls of exec_string_array_unterminated_false.c with arrays that end
// in a null pointer and strings that end in their objects; a null envp,
// which Linux takes as empty, is not read. Each call only reads its arrays
// and their strings, so none leaves a string without its end for the next.
#define _GNU_SOURCE
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int __VERIFIER_nondet_int(void);

static const char path[] = "/nonexistent-vereda";

int main(void) {
  char s[2] = {'#', 0};
  char *argv[4] = {"x", s, 0, 0};
  char *envp[2] = {s, 0};
  // The null entry may come earlier.
  if (__VERIFIER_nondet_int())
    argv[1] = 0;
  execv(path, argv);
  execvp(path, argv);
  execve(path, argv, envp);
  execve(path, argv, 0);
  execle(path, "x", s, (char *)0, envp);
  execvpe(path, argv, envp);
  fexecve(-1, argv, envp);
  pid_t pid;
  posix_spawn(&pid, path, 0, 0, argv, envp);
  posix_spawnp(&pid, path, 0, 0, argv, envp);
  // An allocation checked for null, read from its second entry.
  char **heap = malloc(3 * sizeof *heap);
  if (!heap)
    return 0;
  heap[0] = "x";
  heap[1] = s;
  heap[2] = 0;
  execv(path, heap + 1);
  free(heap);
  puts(argv[0]);
  puts(envp[0]);
  return 0;
}
