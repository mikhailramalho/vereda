// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// The label an asm calls is all another asm holds, which ir drops as an asm
// that runs nothing; the loop after it still runs (#1400).
void never_called(void) {
  __asm__ __volatile__("spin:");
  for (;;)
    ;
}

int main(void) {
  __asm__ __volatile__("call spin" : : : "memory");
  return 0;
}
