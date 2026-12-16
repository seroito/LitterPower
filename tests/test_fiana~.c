// object: lp.fiana~
/*
 *	lp.fiana~: base frequency (2026-12-16, user's finding T4-15: with exp or sinh the orbit
 *	restarts every 2nd sample, a tone at half the sample rate, so it sounds like silence).
 *	See basefreq_check.h.
 */
#include "lptest.h"
#include "Chaos/latoocarfian~.c"
#include "maxcall.h"
#include "basefreq_check.h"

static void Run(void* iMe, long iVec, long iN, double* o0, double* o1)
	{
	short	count[8] = { 0 };
	long	k;
	DoDSP(iMe, NULL, count, kSR, iVec, 0);
	for (k = 0; k < iN; k += iVec) {
		double* outs[2] = { o0 + k, o1 + k };
		Performfiana(iMe, NULL, NULL, 0, outs, 2, iVec, 0, NULL);
		}
	}

static void* MakeFunc(const char* iFunc, double iFreq, int iInterp)
	{
	static const double v[6] = { 2.5, 1.25, 1.5, 0.75, 0.5, 0.25 };
	t_atom a[9];
	int j;
	atom_setsym(a, gensym(iFunc));
	for (j = 0; j < 6; j += 1) atom_setfloat(a + 1 + j, v[j]);
	atom_setfloat(a + 7, iFreq); atom_setlong(a + 8, iInterp);
	return Newfiana(NULL, (iFreq < 0) ? 7 : 9, a);			// negative: without the new arguments
	}

static void* Make(double iFreq, int iInterp)	{ return MakeFunc("sin", iFreq, iInterp); }

static void Orbit(double* o0, double* o1, long n)
	{
	double x = 0.5, y = 0.25;
	while (n-- > 0) {
		double xx = sin(2.5 * y) + 1.5 * sin(2.5 * x);
		y = sin(1.25 * x) + 0.75 * sin(1.25 * y);
		*o0++ = x = xx; *o1++ = y;
		}
	}

int main(void)
	{
	enum { N = 48000 };
	static double x[N], y[N];
	int f;
	ext_main(NULL);
	BaseFreqCheck("lp.fiana~", Make, Run, Orbit, (void (*)(void*, double)) DoFreq,
				  (void (*)(void*, long)) DoInterp, 2.5);
	
	// Every function: finite, at most the runaway bound; exp and sinh are no longer a tone at
	// half the sample rate (the sign of the slope changed at every sample)
	for (f = fnFirst; f <= fnLast; f += 1) {
		long j, turns = 0;
		Run(MakeFunc(kFuncNames[f], 500.0, 1), 64, N, x, y);
		CHECK(lptest_finite(x, N) && lptest_finite(y, N), "%s at 500 Hz: not finite", kFuncNames[f]);
		for (j = 0; j < N; j += 1)
			if (fabs(x[j]) > kRunaway || fabs(y[j]) > kRunaway) break;
		CHECK(j == N, "%s at 500 Hz: %g at sample %ld", kFuncNames[f], x[j % N], j);
		for (j = 2; j < N; j += 1) turns += ((x[j] - x[j-1]) * (x[j-1] - x[j-2]) < 0.0);
		CHECK(turns <= 1000, "%s at 500 Hz: %ld changes of direction in a second", kFuncNames[f], turns);
		}
	
	// "set x y" (2026-12-16): registered with two typed floats it did nothing in Max 9 on Windows
		{
		tfiana*	me = (tfiana*) Newfiana(NULL, 0, NULL);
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
		tfiana*	me = (tfiana*) Newfiana(NULL, 0, NULL);
		me->fnA = fnSin; me->fnB = fnCos; me->fnC = fnTan; me->fnD = fnExp;
		me->a = 2.0; me->b = 3.0; me->c = 4.0; me->d = 5.0;
		gLPPosted[0] = 0;
		DoTattle(me);
		CHECK(strstr(gLPPosted, "x' = sin(2.000000 y) + 4.000000 cos(2.000000 x)\n") != NULL, "tattle, first line");
		CHECK(strstr(gLPPosted, "y' = tan(3.000000 x) + 5.000000 exp(3.000000 y)\n") != NULL, "tattle, second line");
		}
	return lptest_result();
	}
