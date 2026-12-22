// RUN: --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
extern void __VERIFIER_assume(int);
int main(void) {
  char b[2];
  ssize_t r = read(0, b, 3);
  __VERIFIER_assume(r == 3);
}
