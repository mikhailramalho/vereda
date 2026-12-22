// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// An inline asm with a jump may loop where no walk sees it, so termination
// stays unknown even though this jump only goes on (#1368).
int main(void) {
  for (int i = 0; i < 8; i++)
    __asm__ __volatile__("jmp 1f\n1:");
  return 0;
}
