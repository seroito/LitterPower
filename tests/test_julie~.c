// object: lp.julie~
/*
 *	lp.julie~: base frequency (2026-12-16, user's finding T4-12: at one step per sample nearly
 *	the whole sound lies above 8 kHz). Frequency 0 (default) is the old behaviour; else the
 *	orbit's values appear one after the other, freq per second, held or joined by lines.
 */
#include "lptest.h"
#include "Chaos/julia~.c"
#include "basefreq_check.h"

static void Run(void* iMe, long iVec, long iN, double* o0, double* o1)
	{
	short	count[8] = { 0 };
	long	k;
	BuildDSPChain(iMe, NULL, count, kSR, iVec, 0);
	for (k = 0; k < iN; k += iVec) {
		double* outs[2] = { o0 + k, o1 + k };
		PerformJulieStatic(iMe, NULL, NULL, 0, outs, 2, iVec, 0, NULL);
		}
	}

static void* Make(double iFreq, int iInterp)
	{
	t_atom a[6];
	atom_setfloat(a, 0.1); atom_setfloat(a + 1, 0.05);
	atom_setfloat(a + 2, -1.8); atom_setfloat(a + 3, 0.0);
	atom_setfloat(a + 4, iFreq); atom_setlong(a + 5, iInterp);
	return NewJulie(NULL, (iFreq < 0) ? 4 : 6, a);			// negative: without the new arguments
	}

static void Orbit(double* o0, double* o1, long n)
	{
	double r = 0.1, i = 0.05, c = -1.8;
	while (n-- > 0) {
		double rr = r * r - i * i + c, ii = 2 * r * i + 0.0;
		if (rr * rr + ii * ii > 4.0) { rr = 0.1; ii = 0.05; }
		*o0++ = r = rr; *o1++ = i = ii;
		}
	}

int main(void)
	{
	static double sig[64], out0[64], out1[64], zero[64];
	double* ins[4] = { zero, zero, sig, zero };
	double* outs[2] = { out0, out1 };
	tJulie* me;
	int j;
	ext_main(NULL);
	BaseFreqCheck("lp.julie~", Make, Run, Orbit, (void (*)(void*, double)) DoFreq,
				  (void (*)(void*, long)) DoInterp, 2.0);
	
	// A signal at the c inlet is read when a step is due
	me = Make(kSR / 32.0, 0);
	BuildDSPChain(me, NULL, (short[8]) { 0, 0, 1, 0 }, kSR, 64, 0);
	for (j = 0; j < 64; j += 1) sig[j] = (j == 0) ? -1.0 : (j == 32) ? -0.5 : 99.0;
	PerformJulieDynamic(me, NULL, ins, 4, outs, 2, 64, 0, (void*) (intptr_t) (1 << inletCReal));
	CHECK(fabs(out0[0] - (-0.9925)) < 1e-6 && out0[31] == out0[0], "c signal, 1st step: %g", out0[0]);
	CHECK(fabs(out0[32] - (0.9925 * 0.9925 - 0.01 * 0.01 - 0.5)) < 1e-6 && out0[63] == out0[32],
		  "c signal, 2nd step: %g", out0[32]);
	return lptest_result();
	}
