// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
struct __attribute__((packed)) Cell {
  char pad;
  unsigned value;
};
void drain(struct Cell *p) {
  while (((uintptr_t)&p->value & 3u) != 0 || p->value > 0)
    --p->value;
}
int main(void) {
  _Alignas(8) struct Cell cell = {0, 100};
  drain(&cell);
  return 0;
}
