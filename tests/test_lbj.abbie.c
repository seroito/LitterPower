// object: lbj.abbie
/*
 *	lbj.abbie fill functions (char, long, float32, float64) with every combination of extreme
 *	alpha and beta: finite, no hang. Tiny alpha and beta gave NaN until 2026 (Joehnk 0/0).
 */
#include "lptest.h"
#include "Jitter/lbj.abbie.c"
#include "jitcheck.h"
#include "distcheck.h"

	// The fill functions against the exact beta distribution (Cheng BC was wrong until 2026-12-15)
static void Distribution(void)
	{
	static const double ps[][2] = { { 0.5, 2 }, { 2, 0.5 }, { 0.3, 5 }, { 1, 3 }, { 0.7, 0.7 }, { 0.3, 0.9 },
									{ 0.3, 0.4 }, { 1.5, 2 }, { 5, 3 } };
	static double	v[20 * kN];
	unsigned		i, k, n;
	OPS; (void) oc; (void) ol; (void) of;
	for (i = 0; i < sizeof ps / sizeof *ps; i += 1) {
		jcobAbbie* me = (jcobAbbie*) calloc(1, sizeof(jcobAbbie));
		t_atom	a, b;
		double	ks;
		Taus88Seed(&me->tausData, 5);
		atom_setfloat(&a, ps[i][0]);	atom_setfloat(&b, ps[i][1]);
		AbbieSetAlpha(me, NULL, 1, &a);	AbbieSetBeta(me, NULL, 1, &b);
		for (k = n = 0; k < 20; k += 1) {
			AbbieDoubleVector(&me->tausData, me->alg[0], &me->params[0], kN, &od);
			memcpy(v + k * kN, dBuf, sizeof dBuf);
			}
		ks = KS(v, 20 * kN, BetaP, ps[i]);
		CHECK(ks < 1.95, "float64, alpha %g beta %g: distance %g", ps[i][0], ps[i][1], ks);
		free(me);
		}
	}

int main(void)
	{
	static const double vs[] = { -1, 0, 1e-300, 1e-9, 0.01, 0.5, 1, 2, 1000, 1e6, 1e300 };
	unsigned i, j;
	OPS;
	signal(SIGALRM, Hung);
	for (i = 0; i < sizeof vs / sizeof *vs; i += 1)
	for (j = 0; j < sizeof vs / sizeof *vs; j += 1) {
		jcobAbbie* me = (jcobAbbie*) calloc(1, sizeof(jcobAbbie));
		t_atom a, b;
		Taus88Seed(&me->tausData, 1);
		atom_setfloat(&a, vs[i]);
		atom_setfloat(&b, vs[j]);
		snprintf(gWhere, sizeof gWhere, "alpha %g beta %g", vs[i], vs[j]);
		alarm(5);
		AbbieSetAlpha(me, NULL, 1, &a);
		AbbieSetBeta(me, NULL, 1, &b);
		AbbieCharVector(&me->tausData, me->alg[0], &me->params[0], kN, &oc);
		AbbieLongVector(&me->tausData, me->alg[0], &me->params[0], kN, &ol);
		AbbieFloatVector(&me->tausData, me->alg[0], &me->params[0], kN, &of);
		AbbieDoubleVector(&me->tausData, me->alg[0], &me->params[0], kN, &od);
		CheckF(gWhere);
		free(me);
		}
	CHECK(gBad == 0, "%ld combinations not finite", gBad);
	alarm(60);
	Distribution();
	return lptest_result();
	}
