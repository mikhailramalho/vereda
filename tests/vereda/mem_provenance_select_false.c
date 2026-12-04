// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// A stored pointer to p keeps p among what the bodyless writer may write.
#define INVERT
#include "mem_provenance_select.c"
