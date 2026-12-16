/*
 *	basefreq_check.h: checks of LitterBaseFreq.h through an object that uses it (lp.julie~,
 *	lp.fiana~). iOrbit computes the map on its own, without the object's code.
 */
#pragma once

#define kSR		48000.0

typedef void* (*tMake)(double iFreq, int iInterp);
typedef void (*tRun)(void* me, long iVec, long iN, double* o0, double* o1);
typedef void (*tOrbit)(double* o0, double* o1, long n);

static void BaseFreqCheck(const char* iName, tMake iMake, tRun iRun, tOrbit iOrbit,
						  void (*iFreq)(void*, double), void (*iInterp)(void*, long), double iPeak)
	{
	enum { N = 48000, kSteps = 500, kSPC = 96 };
	static double a[N], b[N], r0[N], r1[N], c[N], d[N];
	static const double off[] = { -1.0, 0.0, kSR, 1e9 };	// -1: no base frequency argument
	long	j, k, bad;
	double	worst;
	void*	me;
	
	iOrbit(r0, r1, N);
	
	// Default, 0, and at or above the sample rate: one step per sample, as before 2026
	for (k = 0; k < 4; k += 1) {
		iRun(iMake(off[k], 1), 64, N, a, b);
		for (bad = 0, j = 0; j < N; j += 1) bad += (a[j] != r0[j] || b[j] != r1[j]);
		CHECK(bad == 0, "%s, base frequency %g: %ld samples differ from the orbit", iName, off[k], bad);
		}
	me = iMake(500.0, 1);
	iFreq(me, -3.0); iRun(me, 64, 64, a, b);
	CHECK(a[1] == r0[1], "%s, freq -3 is not 'every sample'", iName);
	me = iMake(500.0, 1);
	iFreq(me, NAN); iRun(me, 64, 64, a, b);
	CHECK(a[1] == r0[1], "%s, freq NaN is not 'every sample'", iName);
	
	// 500 Hz, held: the same values, each for 96 samples (+-1: rounding of the phase)
	iRun(iMake((double) kSteps, 0), 64, N, a, b);
	for (bad = 0, k = 0; k < kSteps; k += 1)
		for (j = 1; j < kSPC - 1; j += 1)
			bad += (a[k * kSPC + j] != r0[k] || b[k * kSPC + j] != r1[k]);
	CHECK(bad == 0, "%s, 500 Hz held: %ld samples differ", iName, bad);
	
	// 500 Hz, linear: never jumps, and arrives at each value one step later
	iRun(iMake((double) kSteps, 1), 64, N, a, b);
	for (worst = 0.0, j = 1; j < N; j += 1) worst = fmax(worst, fabs(a[j] - a[j-1]));
	CHECK(worst <= 2.0 * iPeak / kSPC * 1.01, "%s, 500 Hz linear: jump of %g", iName, worst);
	for (worst = 0.0, k = 0; k + 1 < kSteps; k += 1)
		worst = fmax(worst, fabs(a[(k + 1) * kSPC - 1] - r0[k]));
	CHECK(worst <= 4.0 * iPeak / kSPC, "%s, 500 Hz linear: misses the values by %g", iName, worst);
	
	// The vector size makes no difference
	iRun(iMake((double) kSteps, 1), 1, N, c, d);
	for (bad = 0, j = 0; j < N; j += 1) bad += (a[j] != c[j] || b[j] != d[j]);
	CHECK(bad == 0, "%s: %ld samples depend on the vector size", iName, bad);
	
	// Changes while it runs: from every sample to 500 Hz without a jump; interp switched
	me = iMake(0.0, 1);
	iRun(me, 64, 640, a, b);
	iFreq(me, 500.0);
	iRun(me, 64, 640, a + 640, b + 640);
	CHECK(fabs(a[640] - a[639]) <= 2.0 * iPeak / kSPC * 1.01,
		  "%s, 0 -> 500 Hz: jump of %g", iName, a[640] - a[639]);
	iInterp(me, 0);
	iRun(me, 64, 640, a, b);
	for (bad = 0, j = 1; j < 640; j += 1) bad += (a[j] != a[j-1]);
	CHECK(bad >= 5 && bad <= 8, "%s, interp 0: %ld changes in 640 samples", iName, bad);
	}
