// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdint.h>
static uint32_t word = UINT32_MAX;
static unsigned char flag;
static uint32_t cas(uint32_t expected,uint32_t value){
 __asm__ volatile("lock; cmpxchgl %2,%1":"+a"(expected),"+m"(word):"r"(value):"memory","cc");
 return expected;
}
int main(void){
 int pending=4;
 __asm__ volatile("lock; .pushsection .discard\n nop\n .popsection\n 1: incl %0":"+m"(pending)::"memory","cc");
 assert(pending==5);
 __asm__ volatile("1: lock; incl %0; sete %1":"+m"(word),"=m"(flag)::"memory","cc");
 assert(word==0&&flag==1);
 word=4;uint32_t add=3;
 __asm__ volatile("lock; xaddl %0,%1":"+r"(add),"+m"(word)::"memory","cc");
 assert(word==7&&add==4);
 uint32_t swap=9;
 __asm__ volatile("lock xchgl %0,%1":"+r"(swap),"+m"(word)::"memory","cc");
 assert(word==9&&swap==7);
 assert(cas(9,11)==9&&word==11);
 assert(cas(9,13)==11&&word==11);
 uint32_t input=7;
 __asm__ volatile(".pushsection .discard\nlock; incl %0\n.popsection\nmovl %1,%0":"+m"(word):"r"(input):"memory","cc");
 assert(word==7);
}
