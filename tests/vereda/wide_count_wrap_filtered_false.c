// RUN: --ub-pointer-check=false
// RUN: --ub-pointer-check=false -m32
// RUN: --property unreach-call
// RUN: --property unreach-call -m32
// EXPECT: ^VERIFICATION FAILED$
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
extern void reach_error(void);
int main(void) {
  wchar_t d[1] = {0}, s[1] = {0};
  volatile size_t count = SIZE_MAX / sizeof(wchar_t) + 1;
  wmemcpy(d, s, count);
  // An uncounted extent failure must not assume the access was in bounds.
  reach_error();
}
