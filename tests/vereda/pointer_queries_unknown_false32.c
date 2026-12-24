// RUN: -m32 --multi-property
// EXPECT: FAILED .* line 18 
// EXPECT: FAILED .* line 19 
// EXPECT: FAILED .* line 20 
// EXPECT: FAILED .* line 21 
// EXPECT-NOT: line 22 
// Vereda does not know the object of a pointer from outside the program, nor
// of a literal address, so each of these may hold or not. Null has none.
#include <assert.h>
#include <stddef.h>
size_t __VERIFIER_pointer_object(const void *);
size_t __VERIFIER_pointer_offset(const void *);
extern char *outside(void), *other(void);
int main(void) {
  char x, *a = outside(), *b = other(), *fixed = (char *)4096;
  if (!a || !b)
    return 0;
  assert(__VERIFIER_pointer_object(a) == __VERIFIER_pointer_object(b));
  assert(__VERIFIER_pointer_offset(a) != 0);
  assert(__VERIFIER_pointer_object(a) != __VERIFIER_pointer_object(&x));
  assert(__VERIFIER_pointer_object(fixed) == __VERIFIER_pointer_object(b));
  assert(__VERIFIER_pointer_object(NULL) == __VERIFIER_pointer_offset(NULL));
}
