/*
	File:		RNGDistBeta.h

	Contains:	Header file for RNGDistBeta.c.

	Written by:	Peter Castine

	Copyright:	© 2001-2006 Peter Castine

	Change History (most recent first):

         <1>     16–3–06    pc      first checked in.
*/

/******************************************************************************************
 ******************************************************************************************/


#pragma once

#pragma mark Include Files

#ifndef __LITTERLIB_H__
	#include <float.h>
#include "LitterLib.h"
#endif

#ifndef __MISCUTILS_H__
	#include "MiscUtils.h"
#endif

#ifndef __TAUS88_H__
	#include "Taus88.h"
#endif

#include <math.h>


#pragma mark Constants

enum betaAlg {
	algUndef		= -1,		// Caller may need to flag not having asked
	algConstZero,				// a == 0 && b > 0
	algConstOne,				// a > 0 && b == 0
	algIndeterm,				// a == b == 0
	algUniform,					// a == b == 1.0
	algArcSine,					// a == b == 0.5
	algJoehnk,					// a, b <= 0.5 (at least one strictly less than)
	algChengBB,					// a, b > 1.0
	algChengBC,					// only one of a, b <= 1.0
	
	algCount
	};


#pragma mark Type Definitions

typedef enum betaAlg eBetaAlg;

typedef struct jkParams {
		double		a1,				// 1/a
					b1;				// 1/b
		} tJKParams;

typedef struct bbParams {
		Boolean		mirror;
		double		a,
					b,
					alpha,
					beta,
					gamma;
		} tBBParams;

typedef struct bcParams {
		Boolean		mirror;
		double		a,
					b,
					alpha,
					beta,
					k1,
					k2,
					maxExp;
		} tBCParams;

#pragma mark Global Variables



#pragma mark Function Prototypes

eBetaAlg	RecommendBetaAlg(double, double);

	// Joehnk's ratio y1 / (y1 + y2) with y1 = v1^(1/a), y2 = v2^(1/b). 2026 (found by a test
	// of lbj.abbie): with tiny a and b (about 1e-9) both powers underflow to 0, the sum 0 is
	// accepted, and 0/0 gave NaN. Then the ratio is computed from the logarithms instead,
	// 1 / (1 + y2/y1) with y2/y1 = exp(log y2 - log y1); the same value without the
	// underflow (it is close to 0 or 1, as the distribution is for tiny a and b). All other
	// draws are unchanged. Used by RNGDistBeta.c and lbj.abbie.
static inline double JKRatio(double y1, double sum, double v1, double v2, double a1, double b1)
	{
	if (sum > 0.0)
		return y1 / sum;
	return 1.0 / (1.0 + exp(b1 * log(v2) - a1 * log(v1)));
	}

	// Jöhnk algorithm
void	CalcJKParams	(tJKParams*, double, double);
double	GenBetaJK		(const tJKParams*, tRandomFunc, void*);
double	GenBetaJKTaus88	(const tJKParams*, tTaus88Data*);

	// Cheng BB algorithm
void	CalcBBParams	(tBBParams*, double, double);
double	GenBetaBB		(const tBBParams*, tRandomFunc, void*);
double	GenBetaBBTaus88	(const tBBParams*, tTaus88Data*);

	// One step of Cheng's algorithm BC: true if the pair of uniform deviates (0 < u < 1) is
	// accepted, with the result in oBeta; otherwise the caller draws a new pair.
	// 2026 (wrong before, checked against the exact distribution in tests/test_abbie.c):
	//	- "continue" in do { } while (cond) jumps to cond, so rejected pairs were tested again
	//	  with stale variables (the reason for this function);
	//	- the test needs exp(v) = w/a where the code had v;
	//	- a must be the larger parameter (CalcBCParams).
	// r = w / (b + w); it stays finite when w = a * exp(v) overflows (tiny b).
	// Used by RNGDistBeta.c and lbj.abbie.
static inline int BCAccept(const tBCParams* iParams, double u1, double u2, double* oBeta)
	{
	const double	a = iParams->a,
					b = iParams->b;
	double			v, w, z, r;
	int				quick = 0;

	if (u1 < 0.5) {
		double y = u1 * u2;
		z = u1 * y;
		if (0.25 * u2 + z - y >= iParams->k1) return 0;
		}
	else {
		z = u1 * u1 * u2;
		if (z <= 0.25)				quick = 1;			// Accepted without the test below
		else if (z >= iParams->k2)	return 0;
		}

	v = iParams->beta * log(u1 / (1.0 - u1));
	w = (v > iParams->maxExp) ? DBL_MAX : a * exp(v);
	r = w / (b + w);
	if (!quick && iParams->alpha * log(iParams->alpha / a * r) < log(4.0 * z)) return 0;

	*oBeta = iParams->mirror ? b / (b + w) : r;
	return 1;
	}

	// Cheng BC algorithm
void	CalcBCParams	(tBCParams*, double, double);
double	GenBetaBC		(const tBCParams*, tRandomFunc, void*);
double	GenBetaBCTaus88	(const tBCParams*, tTaus88Data*);

	// arcsine algorithm
static inline double	GenArcsine		(tRandomFunc, void*);
static inline double	GenArcsineTaus88(tTaus88Data*);					 
	// This one's so simple we don't need a Taus88-optimized version, we don't need
	// to precalc parameters, and we can inline it below
	
	// All the other "algorithms" are so trivial that even bothering to define inline
	// functions looking like
	//
	//		double GenBetaConstZero(void)		{ return 0.0; }
	//		double GenBetaConstOne(void)		{ return 1.0; }
	//		double GenBetaConstUnif(...)		{ return ULong2Unit_ZO(...); }
	//		double GenBetaConstIndeterm(...)	{ return (double) iFunc(iData) &x01 ; }
	//
	// seems more trouble than it's worth. 
	// I would do this if we were fully object-oriented, but the current architecture
	// still requires the caller to know a little about what's going on inside this code.


#pragma mark -
#pragma mark Inline Functions & Macros

	
static inline double GenArcsine(tRandomFunc iFunc, void* iData)
	{ return 0.5 * (1.0 - sin( (ULong2Unit_ZO( iFunc(iData) ) - 0.5) * kPi)); }

static inline double GenArcsineTaus88(tTaus88Data* iData)
	{ return 0.5 * (1.0 - sin( (ULong2Unit_ZO( Taus88(iData) ) - 0.5) * kPi)); }

