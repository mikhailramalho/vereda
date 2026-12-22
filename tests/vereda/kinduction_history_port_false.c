// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; unsigned char data[4]; };

static void insw(int port, void *addr, unsigned long count) {
  __asm__ volatile ("rep; insw" : "+D"(addr), "+c"(count) : "d"(port));
}

static void outsw(int port, const void *addr, unsigned long count) {
  __asm__ volatile ("rep; outsw" : "+S"(addr), "+c"(count) : "d"(port));
}

int main(void) {
  struct node first = {&first, {0}}, *head = &first;
  for (unsigned i = 0; i < 6; ++i) {
    struct node *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->next = head;
    if (i == 5) {
      unsigned char *older = head->next->data;
      insw(1, older, 1);
      outsw(1, older, 1);
      if (older[1] == 42 && head->data[1] == 0) reach_error();
    }
    head = p;
  }
  return 0;
}
