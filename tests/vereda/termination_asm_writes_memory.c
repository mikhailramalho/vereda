// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A mov is on the list, but this one writes memory through an indirect
// output: here it resets the counter, so the loop never ends. The proof
// takes no fact about memory across the asm, and the walker refuses an asm
// that may write memory (#1368).
int main(void) {
  for (int i = 0; i < 8; i++)
    __asm__ __volatile__("movl $0, %0" : "=m"(i));
  return 0;
}
