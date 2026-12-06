// EXPECT: ^VERIFICATION UNKNOWN:
// A byte modifier on an immediate does not size the instruction itself.
static unsigned char byte;
int main(void) {
  __asm__ volatile("mov %b1, %%gs:%P0" : "+m"(byte) : "qi"(1));
}
