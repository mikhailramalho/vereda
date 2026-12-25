// The program's own setjmp and longjmp are ordinary functions.
// RUN: --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
int count;
int setjmp(int *env) { count++; return 7; }
void longjmp(int *env, int value) { count++; }
int main(void) {
  int env[1] = {0};
  assert(setjmp(env) == 7);
  longjmp(env, 1);
  assert(count == 2);
  return 0;
}
