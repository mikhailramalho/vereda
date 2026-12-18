// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
struct task_struct { int state; };
extern struct task_struct *current_task;
static struct task_struct *current(void) { struct task_struct *p;
#if __SIZEOF_POINTER__ == 8
 __asm__("movq %%gs:%P1,%0" : "=r"(p) : "p"(&current_task));
#else
 __asm__("movl %%gs:%P1,%0" : "=r"(p) : "p"(&current_task));
#endif
 return p; }
static struct task_struct *parent;
static void *worker(void *arg) { (void)arg; struct task_struct *p = current();
 if (p != current()) reach_error();
 p->state = 42; if (current()->state != 42) reach_error();
 if (p != parent) reach_error(); return 0; }
int main(void) { pthread_t t; parent = current(); parent->state = 13; if (pthread_create(&t, 0, worker, 0)) return 0; pthread_join(t, 0); if (parent->state != 13) reach_error(); return 0; }
