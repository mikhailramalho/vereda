// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// EXPECT: Inductive step k = 1 inconclusive$
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <stdlib.h>
extern void reach_error(void);

struct record { char text[2]; int count; };

int main(void) {
  struct record first = {{0}, 0}, *p = &first;
  for (int i = 0; i < 6; ++i) {
    struct record *q = malloc(sizeof *q);
    if (!q) break;
    q->text[0] = 0;
    q->count = 0;
    struct record *alias = p;
    snprintf(p->text, 2, "x%n", &p->count);
    if (i == 4 && alias->text[0] == 'x' && alias->count == 1) reach_error();
    p = q;
  }
}
