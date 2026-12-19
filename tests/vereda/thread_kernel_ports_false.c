// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static void *worker(void *p) { (void)p; int memory = 17;
 { unsigned char value; __asm__ volatile ("inb %w1, %b0" : "=a"(value) : "Nd"(0x80));
 __asm__ volatile ("outb %b0, %w1" : : "a"(value), "Nd"(0x80)); }
 { unsigned short value; __asm__ volatile ("inw %w1, %0" : "=a"(value) : "Nd"(0x80));
 __asm__ volatile ("outw %0, %w1" : : "a"(value), "Nd"(0x80)); }
 { unsigned int value; __asm__ volatile ("inl %w1, %0" : "=a"(value) : "Nd"(0x80));
 __asm__ volatile ("outl %0, %w1" : : "a"(value), "Nd"(0x80)); }
 unsigned char first, second;
 __asm__ volatile ("inb %w1, %b0" : "=a"(first) : "Nd"(0x80));
 __asm__ volatile ("inb %w1, %b0" : "=a"(second) : "Nd"(0x80));
 if (memory != 17 || first != second) reach_error(); return 0; }
int main(void) { pthread_t t; if (pthread_create(&t, 0, worker, 0)) return 0; pthread_join(t, 0); return 0; }
