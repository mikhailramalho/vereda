// RUN: --property no-overflow --ub-signed-overflow-check
// RUN: --property no-overflow --ub-signed-overflow-check -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
int main(void) {
  wchar_t d[1] = {0}, s[1] = {0};
  volatile size_t count = SIZE_MAX / sizeof(wchar_t) + 1;
  wmemmove(d, s, count);
}
