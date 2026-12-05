// RUN:
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The CIL bool inputs are i32 immediates, while movb changes just one byte.
#include <assert.h>
static struct { unsigned char before, byte, after; } data = {17, 0, 29};
static _Bool flag;
int main(void) {
  __asm__ volatile("movb %1, %%gs:%P0" : "+m"(data.byte) : "qi"(0x80));
  assert(data.byte == 0x80);
  assert(data.before == 17 && data.after == 29);
  __asm__ volatile("movb %1, %%gs:%0" : "+m"(data.byte) : "qi"(-2));
  assert(data.byte == 0xfe);
  assert(data.before == 17 && data.after == 29);
  __asm__ volatile("movb %1, %%gs:%P0" : "+m"(flag) : "qi"(1));
  assert(flag);
  __asm__ volatile("movb %1, %%gs:%0" : "+m"(flag) : "qi"(0));
  assert(!flag);
}
