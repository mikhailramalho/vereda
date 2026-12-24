// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern void reach_error(void);
typedef int function(int);
int inc(int x) { return x + 1; }
int dec(int x) { return x - 1; }
extern function first __attribute__((alias("inc")));
extern function second __attribute__((alias("inc")));
static struct {
  function *call;
  uintptr_t address;
} volatile exports[] = {{first, (uintptr_t)&second}, {dec, (uintptr_t)&dec}};
int main(void) {
  if (exports[0].call != inc || exports[0].call != second ||
      exports[0].call == exports[1].call ||
      exports[0].address != (uintptr_t)&inc || first(2) != 3 ||
      exports[0].call(4) != 5)
    reach_error();
}
