// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// #853: source pointer slots and roots surviving a function return.
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
struct box { char bytes[sizeof(void *)]; };
struct box *root;
static void save(void) { void *p = malloc(10); memcpy(root->bytes, &p, sizeof p); }
int main(void) {
  root = malloc(sizeof *root); if (!root) return 0;
  *root = (struct box){{0}};
  save(); void *p; memcpy(&p, root->bytes, sizeof p); free(p); free(root); root = 0;
}
