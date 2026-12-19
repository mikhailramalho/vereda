// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// A sequential program reads the current task through the kernel's asm but
// never defines task_struct: it only stores and compares the pointer.
#include <stddef.h>
void reach_error(void);
struct task_struct;
extern struct task_struct *current_task;
static struct task_struct *current(void) {
  struct task_struct *p;
  __asm__("movq %%gs:%P1,%0" : "=r"(p) : "p"(&current_task));
  return p;
}
struct mutex { struct task_struct *owner; int locked; };
static void lock(struct mutex *m) { if (m->locked) reach_error(); m->locked = 1; m->owner = current(); }
static void unlock(struct mutex *m) { m->locked = 0; m->owner = NULL; }
int main(void) {
  struct mutex m = {NULL, 0};
  lock(&m);
  unlock(&m);
  lock(&m);
  unlock(&m);
  if (m.owner) reach_error();
  return 0;
}
