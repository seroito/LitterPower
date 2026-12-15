// object: lp.abbie
/*
 *	Beta distribution (RNGDistBeta.c; lp.abbie, lp.bibi): every algorithm against the exact
 *	distribution. Until 2026-12-15 Cheng's algorithm BC (a parameter <= 1) was wrong: the
 *	smaller parameter in the place of the larger one, v instead of exp(v) in the acceptance
 *	test, and "continue" in do-while tested rejected draws with stale variables.
 */
#include "lptest.h"
#include "Continuous/abbie.c"
#include "distcheck.h"

enum { kN = 100000 };
static double v[2][kN];
static UInt32 Raw(void* d) { return Taus88((tTaus88Data*) d); }

int main(void)
	{
	static const double ps[][2] = {
		{ 0.5, 2 }, { 2, 0.5 }, { 0.9, 1.5 }, { 0.3, 5 }, { 1, 3 }, { 3, 1 }, { 0.1, 10 }, { 10, 0.1 },
		{ 0.7, 0.7 }, { 0.3, 0.9 }, { 0.9, 0.3 }, { 1, 0.4 }, { 0.01, 0.8 }, { 0.5, 100 },	// Cheng BC
		{ 0.3, 0.4 }, { 0.5, 0.1 },															// Joehnk
		{ 1.5, 2 }, { 5, 3 }, { 20, 30 } };													// Cheng BB
	static const double extreme[] = { 1e-300, 1e-100, 1e-9, 1e-3, 0.51, 1, 1.0001, 50, 1e6, 1e100, 1e300 };
	unsigned i, j, k, n;
	long bad = 0;
	tTaus88Data t;
	DistSelfTest();
	Taus88Seed(&t, 4711);
	for (i = 0; i < sizeof ps / sizeof *ps; i += 1) {
		double		a = ps[i][0], b = ps[i][1];
		eBetaAlg	alg = RecommendBetaAlg(a, b);
		tJKParams	jk;		tBBParams bb;	tBCParams bc;
		CalcJKParams(&jk, a, b);	CalcBBParams(&bb, a, b);	CalcBCParams(&bc, a, b);
		for (n = 0; n < kN; n += 1) {
			v[0][n] = alg == algJoehnk ? GenBetaJKTaus88(&jk, &t) : alg == algChengBB
						? GenBetaBBTaus88(&bb, &t) : GenBetaBCTaus88(&bc, &t);
			v[1][n] = alg == algJoehnk ? GenBetaJK(&jk, Raw, &t) : alg == algChengBB
						? GenBetaBB(&bb, Raw, &t) : GenBetaBC(&bc, Raw, &t);
			}
		for (k = 0; k < 2; k += 1) {
			double ks = KS(v[k], kN, BetaP, ps[i]);
			CHECK(ks < 1.95, "a %g b %g, %s: distance %g", a, b, k ? "generic" : "Taus88", ks);
			}
		}
	for (i = 0; i < sizeof extreme / sizeof *extreme; i += 1)
	for (j = 0; j < sizeof extreme / sizeof *extreme; j += 1) {
		tBCParams bc;
		if (RecommendBetaAlg(extreme[i], extreme[j]) != algChengBC) continue;
		CalcBCParams(&bc, extreme[i], extreme[j]);
		for (n = 0; n < 5000; n += 1) {
			double x = GenBetaBCTaus88(&bc, &t);
			bad += !(x >= 0.0 && x <= 1.0);
			}
		}
	CHECK(bad == 0, "%ld values outside 0..1 for extreme parameters", bad);
	return lptest_result();
	}
