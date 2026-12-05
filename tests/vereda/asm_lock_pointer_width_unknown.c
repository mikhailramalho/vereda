// A valid partial-width swap is outside the existing typed lowering.
// RUN: -m64
// EXPECT: ^VERIFICATION UNKNOWN:
static int a;
static int *slot = &a;
int main(void) {
  unsigned old = 0x12345678;
  __asm__ volatile("lock; xchgl %0,%1" : "+r"(old), "+m"(slot) :: "memory");
}
