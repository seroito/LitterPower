// object: lp.lana
/*
 *	lp.lana (2026-11-26, as lp.vera*): a point that is no longer finite starts again at x0 y0
 *	and DoNext() reports inf, -inf or nan for the right outlet; no output is ever inf or NaN;
 *	with bounded functions (the default sin) there is never a restart.
 */
#include "lptest.h"
#include "Chaos/latoocarfian.c"
#include "maxcall.h"

int main(void)
	{
	static const double ab[] = { -3, -1.5, -0.5, 0.5, 1, 1.5, 2, 3 }, cd[] = { 0.5, 1, 1.5, 2 };
	long	restarts = 0, sinRestarts = 0;
	int		f;
	unsigned i, j, k;

	ext_main(NULL);
	for (f = fnFirst; f <= fnLast; f += 1)
	for (i = 0; i < 8; i += 1)
	for (j = 0; j < 8; j += 1)
	for (k = 0; k < 4; k += 1) {
		tLana*	me = (tLana*) NewLana(gensym("lp.lana"), 0, NULL);
		int		s;

		me->fnA = me->fnB = me->fnC = me->fnD = (tFunction) f;
		me->a = ab[i]; me->b = ab[j]; me->c = me->d = cd[k];
		me->x = me->x0 = 0.1;
		me->y = me->y0 = 0.1;
		for (s = 0; s < 1000; s += 1) {
			const char* r = DoNext(me);
			CHECK(isfinite(me->x) && isfinite(me->y), "function %d, a %g, b %g: point not finite", f, ab[i], ab[j]);
			if (r != NULL) {
				restarts += 1;
				sinRestarts += (f == fnSin);
				CHECK(!strcmp(r, "inf") || !strcmp(r, "-inf") || !strcmp(r, "nan"), "message %s", r);
				CHECK(me->x == me->x0 && me->y == me->y0, "restart not at x0 y0");
				}
			}
		free(me);
		}
	CHECK(restarts > 0, "expected restarts (unbounded functions), found none");
	CHECK(sinRestarts == 0, "sin restarted %ld times", sinRestarts);
	
	// "set x y" (2026-12-16): registered with two typed floats it did nothing in Max 9 on Windows
		{
		tLana*	me = (tLana*) NewLana(gensym("lp.lana"), 0, NULL);
		static const double	v[] = { 0.25, -0.5 };
		static const long	w[] = { 2, -1 };
		lpSendList(me, "set", v, 2);
		CHECK(me->x0 == 0.25 && me->y0 == -0.5, "set 0.25 -0.5 gave %g %g", (double) me->x0, (double) me->y0);
		lpSendInts(me, "set", w, 2);
		CHECK(me->x0 == 2.0 && me->y0 == -1.0, "set 2 -1 gave %g %g", (double) me->x0, (double) me->y0);
		lpSendList(me, "set", v, 1);
		CHECK(me->x0 == 2.0 && me->y0 == -1.0, "set with one number changed the point");
		}
	// tattle prints the formula that is computed (2026-12-16: parameters, functions or x and y were swapped)
		{
		tLana*	me = (tLana*) NewLana(gensym("lp.lana"), 0, NULL);
		me->fnA = fnSin; me->fnB = fnCos; me->fnC = fnTan; me->fnD = fnExp;
		me->a = 2.0; me->b = 3.0; me->c = 4.0; me->d = 5.0;
		gLPPosted[0] = 0;
		DoTattle(me);
		CHECK(strstr(gLPPosted, "x' = sin(2.000000 y) + 4.000000 tan(2.000000 x)\n") != NULL, "tattle, first line");
		CHECK(strstr(gLPPosted, "y' = cos(3.000000 x) + 5.000000 exp(3.000000 y)\n") != NULL, "tattle, second line");
		}
	return lptest_result();
	}
