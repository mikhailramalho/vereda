// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Selecting reachability must not add or assume memory safety.
#include <assert.h>
#include <unistd.h>
int main(void) {
  char b[2];
  ssize_t r = read(0, b, 3);
  assert(r >= -1 && r <= 3);
}
