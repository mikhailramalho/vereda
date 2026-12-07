
static struct item {
	struct item *next;
} *A;

int main()
{
	A = malloc(sizeof(*A));
	A->next = A;
}
// Imported from ESBMC regression/esbmc/memsafety-circular
// RUN: --force-malloc-success --memory-leak-check --no-reachable-memory-leak
// EXPECT: ^VERIFICATION SUCCESSFUL$
