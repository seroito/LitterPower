// object: lbj.pfishie
/*
 *	lbj.pfishie: mean and range of the matrix values for a new object (lambda 1) and after
 *	setting lambda. Until 2026-12-15 a new object had no threshold (0), so its values were
 *	noise from 0 to 255, also with "@lambda 1" (the setter skips an unchanged value).
 */
#include "lptest.h"
#include "Jitter/lbj.pfishie.c"
#include "jitcheck.h"

void* jit_object_alloc(void* c) { (void) c; return calloc(1, sizeof(jcobPfishie)); }

static void Mean(jcobPfishie* me, const char* what, double lambda)
	{
	enum { kW = 64, kH = 64, kP = 4 };
	static unsigned char m[kW * kH * kP];
	t_jit_matrix_info info;
	long i, dim[2] = { kW, kH };
	double sum = 0.0, mean, spread = sqrt(lambda > 127.5 ? 255.0 - lambda : lambda);
	int lo = 255, hi = 0;
	memset(&info, 0, sizeof info);
	info.planecount = kP;		info.dimcount = 2;
	info.dim[0] = kW;			info.dim[1] = kH;
	info.dimstride[0] = kP;		info.dimstride[1] = kW * kP;
	snprintf(gWhere, sizeof gWhere, "%s", what);
	signal(SIGALRM, Hung);
	alarm(10);
	RecurseDimensions(me, 2, dim, kP, &info, (char*) m);
	for (i = 0; i < kW * kH * kP; i += 1) {
		sum += m[i];
		if (m[i] < lo) lo = m[i];
		if (m[i] > hi) hi = m[i];
		}
	mean = sum / (kW * kH * kP);
	CHECK(fabs(mean - lambda) <= 0.05 * spread + 1e-9, "%s: mean %g, not %g", what, mean, lambda);
	CHECK(lo >= lambda - 9 * spread - 1 && hi <= lambda + 9 * spread + 1, "%s: %d..%d", what, lo, hi);
	}

int main(void)
	{
	static const double ls[] = { 1, 4, 0, 5, 20, 1, 100, 128, 200, 255, 1 };
	unsigned i, j;
	jcobPfishie* me = PfishieJitNew();
	Mean(me, "new object", 1.0);
	for (i = 0; i < sizeof ls / sizeof *ls; i += 1) {
		char what[40];
		t_atom a[4];
		for (j = 0; j < 4; j += 1) atom_setfloat(&a[j], ls[i]);
		if (i == 0) { free(me); me = PfishieJitNew(); }		// @lambda 1 on a new object
		PfishieSetLambda(me, NULL, 4, a);
		snprintf(what, sizeof what, "lambda %g", ls[i]);
		Mean(me, what, ls[i]);
		}
	free(me);
	return lptest_result();
	}
