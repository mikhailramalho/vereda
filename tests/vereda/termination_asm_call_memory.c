// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^SCEV bounds every loop and no function recurses$
// An asm that calls a routine outside the program and says it writes memory
// hides no loop when the program takes no function's address: SCEV bounds
// the loop with what the routine may write unknown (#1388).
int main(void) {
  unsigned n = 1;
  for (unsigned i = 0; i < 8; i++)
    __asm__ __volatile__("call poke_outside" : : "a"(&n) : "memory");
  return 0;
}
