// object: lp.gammer
/*
 *	lp.gammer (2026-11-26, found by tests/fuzz.py): an order of 0 or below looped for ever
 *	(Max froze). Now 0 gives the degenerate distribution (always 0, as the help file says),
 *	a negative order is refused and the current one kept; every valid order gives finite
 *	values. A hang ends the test after 10 s (SIGALRM).
 *
 *	2026-12-15: every order against the exact distribution; non-integer orders above 1
 *	(algorithm GD) were slightly off ("continue" in do-while).
 */
#include "lptest.h"
#include "Continuous/gammer.c"
#include "distcheck.h"
#include <signal.h>
#include <unistd.h>

extern long gLPNonFinite, gLPOutputs;		// maxstubs.c: outlet values that were not finite

static void Hung(int sig)
	{
	(void) sig;
	printf("FAILED: hang (endless loop)\n");
	fflush(stdout);
	_exit(1);
	}

static UInt32 Raw(void* d) { return Taus88((tTaus88Data*) d); }

static void Distribution(void)
	{
	enum { kN = 200000 };
	static double		v[2][kN];
	static const double orders[] = { 1.5, 1.1, 2.5, 3.5, 3.7, 5.5, 10.5, 13.1, 20.5, 100.5,
									 0.1, 0.9, 1, 4, 13, 14, 30, 200 };
	tTaus88Data	t;
	unsigned	i, k, n;
	DistSelfTest();
	Taus88Seed(&t, 815);
	for (i = 0; i < sizeof orders / sizeof *orders; i += 1) {
		double			a = orders[i];
		eGammaAlg		alg = RecommendGammaAlg(a);
		tGammaGDParams	gd;
		if (alg == algGD) CalcGDParams(&gd, a, 1.0);
		for (n = 0; n < kN; n += 1) {
			v[0][n] = alg == algGD ? GenGammaGDTaus88(&gd, &t)
					: alg == algGS ? GenGammaGSTaus88(a, 1.0, CalcGSGamma(a), &t)
					: alg == algErlDir ? GerErlangDirTaus88((UInt32) a, 1.0, &t)
					: GenErlangRejTaus88((UInt32) a, 1.0, CalcErlangRejGamma((UInt32) a), &t);
			if (alg == algGD) v[1][n] = GenGammaGD(&gd, Raw, &t);
			}
		for (k = 0; k < (alg == algGD ? 2 : 1); k += 1) {
			double ks = KS(v[k], kN, GammaP, &a);
			CHECK(ks < 1.95, "order %g, %s: distance %g", a, k ? "generic" : "Taus88", ks);
			}
		}
	}

int main(void)
	{
	static const double bad[]	= { -1e-9, -0.5, -1.0, -10.0, -1e6 };
	static const double good[]	= { 1e-12, 1e-6, 0.001, 0.1, 0.5, 1.0, 2.0, 13.0, 14.0, 100.5, 1e6 };
	objGammer*	me;
	unsigned	i;
	int			k;

	signal(SIGALRM, Hung);
	alarm(10);
	ext_main(NULL);
	me = (objGammer*) GammerNew(0.0, 0.0, 0);

	for (i = 0; i < sizeof good / sizeof *good; i += 1) {
		GammerOrder(me, good[i]);
		gLPNonFinite = 0;
		for (k = 0; k < 2000; k += 1)
			GammerBang(me);
		CHECK(gLPNonFinite == 0, "order %g: %ld values not finite", good[i], gLPNonFinite);
		}

	// Order 0: degenerate, always 0
	GammerOrder(me, 0.0);
	CHECK(me->alg == algUndef, "order 0 should select the degenerate case");
	for (k = 0; k < 100; k += 1)
		GammerBang(me);
	
	GammerOrder(me, 2.0);
	for (i = 0; i < sizeof bad / sizeof *bad; i += 1) {
		eGammaAlg alg = me->alg;
		GammerOrder(me, bad[i]);
		CHECK(me->alg == alg, "order %g changed the algorithm", bad[i]);
		for (k = 0; k < 2000; k += 1)
			GammerBang(me);
		}
	alarm(120);
	Distribution();
	return lptest_result();
	}
