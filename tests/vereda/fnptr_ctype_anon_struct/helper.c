#include "t.h"
extern void reach_error(void);
void f(T *t) {
  if (t->x == 1 && 0)
    reach_error();
}
void (*hook)(T *) = f;
