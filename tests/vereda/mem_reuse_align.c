// RUN: --dump-ir-only
// EXPECT: ^define .*@main\(
// EXPECT-NOT: vereda.address-compares
// A conversion compared only with constants cannot tell a reused address
// from a fresh one, so reuse stays off (#1667).
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { exit(42); }

int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  if ((uintptr_t)p % 4) reach_error();
  free(p);
  return 0;
}
