// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// The program's own memcmp is walked, not folded as the library's.
extern void reach_error(void);
char a, b;
int memcmp(const void *p, const void *q, unsigned long n) { reach_error(); return 0; }
int main(void) { return memcmp(&a, &b, 1); }
