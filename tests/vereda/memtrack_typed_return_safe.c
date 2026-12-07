// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// #853: source pointer slots and roots surviving a function return.
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static void *make(void) { return malloc(10); }
int main(void) { void *p = make(); free(p); }
