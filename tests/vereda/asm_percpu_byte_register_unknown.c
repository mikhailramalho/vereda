// EXPECT: ^VERIFICATION UNKNOWN:
// Without %b1 a dynamic i32 prints a full register, not a byte register.
// Do not silently treat this uncompilable register form as a byte store.
static unsigned char byte;
static volatile int value = 0x1234;
int main(void) {
  int input = value;
  __asm__ volatile("movb %1, %%gs:%P0" : "+m"(byte) : "qi"(input));
}
