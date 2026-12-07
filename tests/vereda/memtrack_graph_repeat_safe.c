// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// Repeated cyclic graph checkpoints must still detect a later unlink.
#include <stdlib.h>
extern void __VERIFIER_assume(int);
struct node { struct node *next; };
static struct node *root;
static volatile int ticks;
__attribute__((noinline)) static void initialise(void) {
  root = malloc(sizeof *root);
  __VERIFIER_assume(root != 0);
  root->next = malloc(sizeof *root);
  __VERIFIER_assume(root->next != 0);
  root->next->next = root;
}
__attribute__((noinline)) static void checkpoint(void) { ++ticks; }
__attribute__((noinline)) static void finish(void) {
  free(root->next);
  root->next = 0;
}
int main(void) {
  initialise();
  checkpoint();
  checkpoint();
  finish();
  abort();
}
