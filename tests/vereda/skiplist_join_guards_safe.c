// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 3 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A skip list (Forester's skiplist_3lvl) keeps every node reachable from
// head through n1. Joining the leak graph's guards for head -> first node
// once folded p or (x or (p and z)) to x, which dropped the only pointer to
// that node and reported a leak at the return of ins3.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct item { struct item *n1, *n2, *n3; };
struct sl { struct item *head, *tail; };

static struct item *alloc(void) {
  struct item *p = malloc(sizeof *p);
  if (!p) abort();
  p->n2 = p->n3 = 0;
  return p;
}

void ins1(struct sl *sl) {
  struct item *h = sl->head, *new = alloc();
  new->n1 = h->n1;
  h->n1 = new;
  if (__VERIFIER_nondet_int()) {
    new->n2 = h->n2;
    h->n2 = new;
    if (__VERIFIER_nondet_int()) {
      new->n3 = h->n3;
      h->n3 = new;
    }
  }
}

void ins2(struct sl *sl) {
  struct item *a1, *a2, *a3, *new;
  a3 = sl->head;
  while (a3->n3 != sl->tail && __VERIFIER_nondet_int())
    a3 = a3->n3;
  a2 = a3;
  while (a2->n2 != a3->n3 && __VERIFIER_nondet_int())
    a2 = a2->n2;
  a1 = a2;
  while (a1->n1 != a2->n2)
    a1 = a1->n1;
  new = alloc();
  new->n1 = a1->n1;
  a1->n1 = new;
  new->n2 = a2->n2;
  a2->n2 = new;
  new->n3 = a3->n3;
  a3->n3 = new;
}

void ins3(struct sl *sl) {
  struct item *a1, *a2, *a3, *new;
  a3 = sl->head;
  while (a3->n3 != sl->tail && __VERIFIER_nondet_int())
    a3 = a3->n3;
  a2 = a3;
  while (a2->n2 != a3->n3 && __VERIFIER_nondet_int())
    a2 = a2->n2;
  a1 = a2;
  while (a1->n1 != a2->n2 && __VERIFIER_nondet_int())
    a1 = a1->n1;
  new = alloc();
  new->n1 = a1->n1;
  a1->n1 = new;
  if (__VERIFIER_nondet_int()) {
    new->n2 = a2->n2;
    a2->n2 = new;
    if (__VERIFIER_nondet_int()) {
      new->n3 = a3->n3;
      a3->n3 = new;
    }
  }
}

int main(void) {
  struct sl *sl = malloc(sizeof *sl);
  if (!sl) abort();
  sl->head = alloc();
  sl->tail = alloc();
  sl->head->n3 = sl->head->n2 = sl->head->n1 = sl->tail;
  sl->tail->n3 = sl->tail->n2 = sl->tail->n1 = 0;
  ins1(sl);
  ins2(sl);
  ins3(sl);
  while (sl->head) {
    struct item *tmp = sl->head;
    sl->head = tmp->n1;
    free(tmp);
  }
  free(sl);
  return 0;
}
