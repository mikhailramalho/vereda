// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static unsigned char v_b;
static void check_b(void) {
 unsigned char value = 37, result;
 __asm__ volatile ("movb %0,%1" : : "q"(value), "m"(v_b) : "memory");
 __asm__ volatile ("movb %1,%0" : "=q"(result) : "m"(v_b) : "memory");
 if (result != 37) reach_error();
 __asm__ volatile ("movb (%1),%0" : "=q"(result) : "r"(&v_b) : "memory");
 if (result != 37) reach_error();
}
static unsigned short v_w;
static void check_w(void) {
 unsigned short value = 37, result;
 __asm__ volatile ("movw %0,%1" : : "r"(value), "m"(v_w) : "memory");
 __asm__ volatile ("movw %1,%0" : "=r"(result) : "m"(v_w) : "memory");
 if (result != 37) reach_error();
 __asm__ volatile ("movw (%1),%0" : "=r"(result) : "r"(&v_w) : "memory");
 if (result != 37) reach_error();
}
static unsigned int v_l;
static void check_l(void) {
 unsigned int value = 37, result;
 __asm__ volatile ("movl %0,%1" : : "r"(value), "m"(v_l) : "memory");
 __asm__ volatile ("movl %1,%0" : "=r"(result) : "m"(v_l) : "memory");
 if (result != 37) reach_error();
 __asm__ volatile ("movl (%1),%0" : "=r"(result) : "r"(&v_l) : "memory");
 if (result != 37) reach_error();
}
#if __SIZEOF_POINTER__ == 8
static unsigned long long v_q;
static void check_q(void) {
 unsigned long long value = 37, result;
 __asm__ volatile ("movq %0,%1" : : "r"(value), "m"(v_q) : "memory");
 __asm__ volatile ("movq %1,%0" : "=r"(result) : "m"(v_q) : "memory");
 if (result != 37) reach_error();
 __asm__ volatile ("movq (%1),%0" : "=r"(result) : "r"(&v_q) : "memory");
 if (result != 37) reach_error();
}
#endif
static void *worker(void *p) { (void)p; check_b(); check_w(); check_l();
#if __SIZEOF_POINTER__ == 8
 check_q();
#endif
 return 0; }
int main(void) { pthread_t t; if (pthread_create(&t, 0, worker, 0)) return 0; pthread_join(t, 0); return 0; }
