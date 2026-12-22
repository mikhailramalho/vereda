// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// #853: return values and independent return checkpoints.
// The bytes hold the whole pointer: a root, as for LeakSanitizer (#2428).
#include <stdlib.h>
#include <string.h>
static char bytes[sizeof(void *)];
static void *root;
static void lose(void) { void *p = malloc(10); memcpy(bytes, &p, sizeof p); }
static void recover(void) { memcpy(&root, bytes, sizeof root); }
int main(void) { lose(); recover(); free(root); }
