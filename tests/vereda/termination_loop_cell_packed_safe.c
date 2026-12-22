// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
struct __attribute__((packed)) Cell {
  char pad;
  unsigned value;
};
void drain(struct Cell *p) {
  while (p->value > 0)
    --p->value;
}
int main(void) {
  _Alignas(8) struct Cell cell = {0, 100};
  drain(&cell);
  return 0;
}
