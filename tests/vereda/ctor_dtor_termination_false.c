// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// RUN: -m32 -DDTOR --termination --prune-const-writes
// RUN: -m64 -DDTOR --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#ifdef DTOR
__attribute__((destructor))
#else
__attribute__((constructor))
#endif
static void spin(void) { while (1) { } }
int main(void) { return 0; }
