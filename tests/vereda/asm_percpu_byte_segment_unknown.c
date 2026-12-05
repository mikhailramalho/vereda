// EXPECT: ^VERIFICATION UNKNOWN:
// A segment prefix on the immediate source is not a per-CPU byte store.
static unsigned char byte;
int main(void) {
  __asm__ volatile("movb %%gs:%1,%0" : "+m"(byte) : "qi"(1) : "memory");
}
