// RUN: -m32 --property=termination
// RUN: -m64 --property=termination
// RUN: -m32 -DDTOR --property=termination
// RUN: -m64 -DDTOR --property=termination
// EXPECT: ^VERIFICATION FAILED$
#ifdef DTOR
__attribute__((destructor))
#else
__attribute__((constructor))
#endif
static void spin(void) { while (1) { } }
int main(void) { return 0; }
