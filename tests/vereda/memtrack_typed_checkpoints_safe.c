// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// #853: return values and independent return checkpoints.
#include <stdlib.h>
#include <string.h>
static void *root;
static char bytes[sizeof(void *)];
static void save(void) { root = malloc(10); memcpy(bytes, &root, sizeof root); }
static void recover(void) { memcpy(&root, bytes, sizeof root); }
int main(void) { save(); recover(); free(root); }
