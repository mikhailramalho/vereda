// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#ifdef NATIVE
#include <unistd.h>
#include <sys/syscall.h>
#if __SIZEOF_POINTER__ == 8
#include <asm/prctl.h>
#endif
#endif
struct byte_slot { unsigned char left, byte, right; };
static struct byte_slot s[7]={{1,0,2},{1,0,2},{1,0,2},{1,0,2},{1,0,2},{1,0,2},{1,0,2}};
static struct byte_slot metadata_slot = {1,0,2};
static volatile uint16_t a=0x1234;
static volatile uint32_t b=0xaabbccdd;
static volatile uint64_t c=UINT64_C(0x123456789abcdef0);
#ifdef NATIVE
static volatile int native_input = -2;
static int __VERIFIER_nondet_int(void) { return native_input; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
#ifndef BYTE_MOVE
#define BYTE_MOVE "movb %b1,%%gs:%0"
#endif
#define STORE(dst,v,constraint) __asm__ volatile(BYTE_MOVE : "+m"((dst).byte) : constraint(v) : "memory")
#ifndef EXPECTED_LOW_BYTE
#define EXPECTED_LOW_BYTE 0x34
#endif
int main(void){
 int symbolic = __VERIFIER_nondet_int();
#ifdef NATIVE
#if __SIZEOF_POINTER__ == 8
 unsigned long base;
 if(syscall(SYS_arch_prctl,ARCH_GET_GS,&base)||base) return 77;
#else
 unsigned short old,flat;
 __asm__ volatile("movw %%gs,%0":"=r"(old));
 __asm__ volatile("movw %%ds,%0":"=r"(flat));
 __asm__ volatile("movw %0,%%gs"::"r"(flat):"memory");
#endif
#endif
 STORE(s[6],symbolic,"q");
#if __SIZEOF_POINTER__ == 8
#define STACK_POINTER "%%rsp"
#else
#define STACK_POINTER "%%esp"
#endif
 __asm__ volatile(".pushsection .discard\n\t.asciz \"%k1\"\n\tlock; addl $0,(" STACK_POINTER ")\n\t.popsection\n\tmovb %b1,%%gs:%0"
                  : "+m"(metadata_slot.byte) : "q"(b) : "memory");
 STORE(s[0],a,"q");
 STORE(s[2],b,"q");
#if __SIZEOF_POINTER__ == 8
 STORE(s[1],a,"r");STORE(s[3],b,"r");
 STORE(s[4],c,"q");STORE(s[5],c,"r");
#endif
#ifdef NATIVE
#if __SIZEOF_POINTER__ == 4
 __asm__ volatile("movw %0,%%gs"::"r"(old):"memory");
 unsigned short restored;
 __asm__ volatile("movw %%gs,%0":"=r"(restored));
 assert(restored==old);
#endif
#endif
 assert(s[0].byte==EXPECTED_LOW_BYTE && s[2].byte==0xdd);
#if __SIZEOF_POINTER__ == 8
 assert(s[1].byte==0x34 && s[3].byte==0xdd);
 assert(s[4].byte==0xf0 && s[5].byte==0xf0);
#endif
 assert(metadata_slot.byte == 0xdd && metadata_slot.left == 1 && metadata_slot.right == 2);
 assert(s[6].byte == (unsigned char)symbolic);
 for(int i=0;i<7;++i)assert(s[i].left==1&&s[i].right==2);

}
