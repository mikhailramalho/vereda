// RUN: --ub-signed-overflow-check --runtime-checks=false --ub-pointer-check=false --prune-const-writes
// RUN: --ub-signed-overflow-check -m32 --runtime-checks=false --ub-pointer-check=false --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
int main(void) {
  wchar_t d[1] = {0}, s[1] = {0};
  volatile size_t count = SIZE_MAX / sizeof(wchar_t) + 1;
  wmemmove(d, s, count);
}
