// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// An inline asm that calls a function of the program runs code no walk
// follows, here a loop, so termination stays unknown (#1388).
void spin(void) {
  for (;;)
    ;
}

int main(void) {
  __asm__ __volatile__("call spin" : : : "memory");
  return 0;
}
