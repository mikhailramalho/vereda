#include "t.h"
extern void reach_error(void);
void f(T *t) {
  if (t->x == 1 && 1)
    reach_error();
}
void (*hook)(T *) = f;
