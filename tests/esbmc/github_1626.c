#include <stdio.h>
#include <stdlib.h>

typedef struct {
} Foo;

void Foo_Execute(Foo *self) {
    Foo *ptr = self;
    printf("pointer value: %s\n", *ptr);
}
int main() {
    Foo *foo = (Foo *)malloc(sizeof(Foo));
    if (foo == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        return -1;
    }
    free(foo);
    Foo_Execute(foo);
    return 0;
}
// Imported from ESBMC regression/esbmc/github_1626
// EXPECT: ^VERIFICATION FAILED$
// Vereda fails it as a format with too few arguments: clang passes the empty
// struct as nothing. The C call passes it, but a struct for %s is undefined
// (C17 7.21.6.1p9) as is the read of *ptr after free, which loads no byte.
