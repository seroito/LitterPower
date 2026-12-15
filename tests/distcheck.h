/*
 *	distcheck.h: compare random numbers with the exact distribution (Kolmogorov-Smirnov).
 *	The regularized incomplete beta and gamma functions are computed by continued fraction
 *	and series (standard formulas), so the tests need no library.
 */
#pragma once
#include <math.h>
#include <stdlib.h>

static double BetaCF(double a, double b, double x)
	{
	double	c = 1.0, d = 1.0 - (a + b) * x / (a + 1.0), h;
	int		m;
	if (fabs(d) < 1e-300) d = 1e-300;
	h = d = 1.0 / d;
	for (m = 1; m < 5000; m += 1) {
		int k;
		double del = 1.0;
		for (k = 0; k < 2; k += 1) {
			double n = k == 0
						? m * (b - m) * x / ((a + 2 * m - 1) * (a + 2 * m))
						: -(a + m) * (a + b + m) * x / ((a + 2 * m) * (a + 2 * m + 1));
			d = 1.0 + n * d;	if (fabs(d) < 1e-300) d = 1e-300;	d = 1.0 / d;
			c = 1.0 + n / c;	if (fabs(c) < 1e-300) c = 1e-300;
			del = d * c;
			h *= del;
			}
		if (fabs(del - 1.0) < 1e-13) break;
		}
	return h;
	}

static double BetaCDF(double x, double a, double b)
	{
	double f;
	if (x <= 0.0) return 0.0;
	if (x >= 1.0) return 1.0;
	f = exp(lgamma(a + b) - lgamma(a) - lgamma(b) + a * log(x) + b * log1p(-x));
	return x < (a + 1.0) / (a + b + 2.0)
			? f * BetaCF(a, b, x) / a
			: 1.0 - f * BetaCF(b, a, 1.0 - x) / b;
	}

static double GammaCDF(double x, double a)
	{
	double	sum, term, n;
	if (x <= 0.0) return 0.0;
	for (n = a, sum = term = 1.0 / a; term > sum * 1e-15; ) { n += 1.0; term *= x / n; sum += term; }
	return fmin(1.0, sum * exp(a * log(x) - x - lgamma(a)));
	}

static double BetaP(double x, const double* p)	{ return BetaCDF(x, p[0], p[1]); }
static double GammaP(double x, const double* p)	{ return GammaCDF(x, p[0]); }

static int CmpDouble(const void* p, const void* q)
	{ double a = *(const double*) p, b = *(const double*) q; return (a > b) - (a < b); }

	// sqrt(n) times the largest distance; above 1.95 only once in 1000 for right values
static double KS(double* v, long n, double (*cdf)(double, const double*), const double* params)
	{
	long	i;
	double	worst = 0.0;
	qsort(v, n, sizeof *v, CmpDouble);
	for (i = 0; i < n; i += 1) {
		double f = cdf(v[i], params);
		if (!(f >= 0.0 && f <= 1.0)) return 1e9;			// NaN in, or wrong range
		if (cdf == BetaP && v[i] > 1.0 - 1e-12) continue;		// double rounds these to 1
		worst = fmax(worst, fmax(f - (double) i / n, (double) (i + 1) / n - f));
		}
	return worst * sqrt((double) n);
	}

static void DistSelfTest(void)
	{
	CHECK(fabs(BetaCDF(0.3, 2, 3) - 0.3483) < 1e-12, "BetaCDF %.15g", BetaCDF(0.3, 2, 3));
	CHECK(fabs(BetaCDF(0.2, 0.5, 0.5) - 2 / M_PI * asin(sqrt(0.2))) < 1e-12, "arc sine");
	CHECK(fabs(BetaCDF(0.2, 0.5, 2) - (1.5 * sqrt(0.2) - 0.5 * pow(0.2, 1.5))) < 1e-12, "beta .5 2");
	CHECK(fabs(GammaCDF(2.0, 1) - (1 - exp(-2.0))) < 1e-12, "GammaCDF");
	CHECK(fabs(GammaCDF(1.0, 0.5) - erf(1.0)) < 1e-12, "GammaCDF .5");
	}
