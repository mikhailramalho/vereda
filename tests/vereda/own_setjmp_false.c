// The program's own setjmp and longjmp are ordinary functions,
// so longjmp returns.
// RUN: --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
int count;
int setjmp(int *env) { count++; return 7; }
void longjmp(int *env, int value) { count++; }
int main(void) {
  int env[1] = {0};
  assert(setjmp(env) == 7);
  longjmp(env, 1);
  assert(0);
  return 0;
}
