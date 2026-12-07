// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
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
