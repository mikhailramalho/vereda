// RUN: --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Input buffer checks follow the pointer-check option.
#include <unistd.h>
int main(void) {
  char b[2];
  read(0, b, 3);
}
