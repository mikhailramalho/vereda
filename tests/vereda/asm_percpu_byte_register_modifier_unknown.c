// EXPECT: ^VERIFICATION UNKNOWN:
static unsigned char byte;
static volatile int input = 0x1234;
int main(void) {
  __asm__ volatile("movb %k1,%%gs:%0" : "+m"(byte) : "q"(input) : "memory");
}
