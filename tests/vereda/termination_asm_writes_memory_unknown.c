// RUN: -m64 --property termination
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// A mov is on the list, but this one writes memory through an indirect
// output: here it resets the counter, so the loop never ends (#1368).
int main(void) {
  for (int i = 0; i < 8; i++)
    __asm__ __volatile__("movl $0, %0" : "=m"(i));
  return 0;
}
