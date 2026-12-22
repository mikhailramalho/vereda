// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --dump-smt-only
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --dump-smt-only
// EXPECT: declare-const \|rank#
// Callee returns still need the exact graph even during an incremental base walk.
// The unlink may or may not happen, so the return's graph is not decided.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct node { struct node *next; };
static struct node *root;
__attribute__((noinline)) static void unlink_next(void) {
  if (__VERIFIER_nondet_int())
    root->next = 0;
}
int main(void) {
  root = malloc(sizeof *root);
  if (!root)
    return 0;
  root->next = malloc(sizeof *root);
  if (!root->next)
    abort();
  root->next->next = root;
  unlink_next();
  abort();
}
