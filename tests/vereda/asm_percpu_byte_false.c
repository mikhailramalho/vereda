// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
static unsigned char byte;
int main(void) {
  __asm__ volatile("movb %1, %%gs:%P0" : "+m"(byte) : "qi"(0x34));
  assert(byte == 0x12);
}
