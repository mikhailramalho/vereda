#include <assert.h>

int main()
{
	int data = 0;
	switch (42) {
	case 42: { // line 7
		data = __VERIFIER_nondet_int(); // line 8
		break;
	}
	default:
		break;
	}
	assert(!data);
}
// Imported from ESBMC regression/esbmc/switch-line-no
// EXPECT: ^\s*FAILED\s+\[main\.assertion\.\d+\]\s+line +14\s
// EXPECT: ^VERIFICATION FAILED$
