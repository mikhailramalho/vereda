// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A memory clobber lets the asm write memory, but the counter lives in a
// register the asm only reads, so the loop ends; the proof takes no fact
// about memory across the asm (#1368).
int main(void) {
  for (int i = 0; i < 8; i++)
    __asm__ __volatile__("movl %0, %%eax" : : "r"(i) : "eax", "memory");
  return 0;
}
