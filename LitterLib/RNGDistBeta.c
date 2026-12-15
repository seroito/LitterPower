/*
	File:		RNGDistBeta.c

	Contains:	Generate Random variates from a beta distribution (including the special
				case of an arcsine distribution).

	Written by:	Peter Castine

	Copyright:	© 2001-2006 Peter Castine

	Change History (most recent first):

         <1>     16–3–06    pc      first checked in.
*/


/******************************************************************************************

	References:
	Cheng, R. C. H., Generating Beta Variates with Non-integral Shape Parameters, Comm. ACM,
	21, 317-322 (1978). (Algorithms BB and BC).
	
	Jöhnk, M.D., Erzeugung von Betaverteilten und Gammaverteilten Zufallszahlen," Metrika,
	vol 8 pp.5-15, 1964.
	 
 ******************************************************************************************/

#pragma mark Include Files

#include "RNGDistBeta.h"				// Also include MiscUtils.h

//#include <math.h>				// For log(), cos(), etc.


#pragma mark Constants
	

#pragma mark Type Definitions


#pragma mark Static (Private) Variables


#pragma mark Initialize Global Variables


#pragma mark Function Prototypes



#pragma mark -
/*****************************  I M P L E M E N T A T I O N  ******************************/
#pragma mark Functions

/******************************************************************************************
 *
 *	RecommendBetaAlg(a, b)
 *	
 ******************************************************************************************/

eBetaAlg
RecommendBetaAlg(
			double a,
			double b)
	
	{
	eBetaAlg result;
	
	if (a == 0.0)
		result = (b == 0.0) ? algIndeterm : algConstZero;
	
	else if (b == 0.0)
		result = algConstOne;
	
	else if (a == 0.5 && b == 0.5)
		result = algArcSine;
	
	else if (a == 1.0 && b == 1.0)
		result = algUniform;
	
	else if (a <= 0.5 && b <= 0.5)
		result = algJoehnk;
	
	else if (a > 1.0 && b > 1.0)
		result = algChengBB;
	
	else result = algChengBC;
	
	return result;
	}


/******************************************************************************************
 *
 *	CalcJKParams(oParams, a, b)
 *	GenBetaJK(iParams, iFunc, iData);
 *	GenBetaJKTaus88(iParams, iData);
 *	
 ******************************************************************************************/

void
CalcJKParams(
	tJKParams*	oParams,
	double		a,
	double		b)
	
	{
	oParams->a1		= 1.0 / a;
	oParams->b1		= 1.0/  b;
	}

double
GenBetaJK(
	const tJKParams*	iParams,
	tRandomFunc			iFunc,
	void*				iData)
	
	{
	double	a1	= iParams->a1,
			b1	= iParams->b1,
			u1, u2, v1, v2;
	
	do  {
	    v1 = u1 = ULong2Unit_zO( iFunc(iData) ),
	    v2 = u2 = ULong2Unit_zO( iFunc(iData) );
		// The following is a slightly compressed implementation of the more explicit:
		//		y1 = u1 ^ 1/a
		//		y2 = u2 ^ 1/b;
		//		s = y1 + y2;
		u1 = pow(u1, a1);
		u2 = pow(u2, b1);
		u2 += u1;				// stash sum in u2 instead of separate register
		} while (u2 > 1.0);
	
    return JKRatio(u1, u2, v1, v2, a1, b1);
	}

double
GenBetaJKTaus88(
	const tJKParams*	iParams,
	tTaus88Data*		iData)
	
	{
	double	a1	= iParams->a1,
			b1	= iParams->b1,
			u1, u2, v1, v2;
	UInt32	s1, s2, s3;
	
	if (iData == NIL)
		iData = Taus88GetGlobals();
	Taus88Load(iData, &s1, &s2, &s3);
	
	do  {
	    v1 = u1 = ULong2Unit_zO( Taus88Process(&s1, &s2, &s3) ),
	    v2 = u2 = ULong2Unit_zO( Taus88Process(&s1, &s2, &s3) );
		// The following is a slightly compressed implementation of the more explicit:
		//		y1 = u1 ^ 1/a
		//		y2 = u2 ^ 1/b;
		//		s = y1 + y2;
		u1 = pow(u1, a1);
		u2 = pow(u2, b1);
		u2 += u1;				// stash sum in u2 instead of separate register
		} while (u2 > 1.0);
	
	Taus88Store(iData, s1, s2, s3);
	
    return JKRatio(u1, u2, v1, v2, a1, b1);
	}



/******************************************************************************************
 *
 *	CalcBBParams(oParams, a, b)
 *	GenBetaBB(iParams, iFunc, iData);
 *	GenBetaBBTaus88(iParams, iData);
 *	
 ******************************************************************************************/

void
CalcBBParams(
	tBBParams*	oParams,
	double		a,
	double		b)
	
	{
	double	alpha,
			beta,
			gamma;
	
	oParams->mirror = (a > b);
	if (oParams->mirror) {
		// swap
		alpha = a; a = b; b = alpha;
		}
	
	alpha	= a + b;
	
	beta	 = a * b;
	beta	+= beta;
	beta	-= alpha;
	beta	 = sqrt((alpha - 2.0) / beta);
	
	gamma	= a + 1.0 / beta;
	
	oParams->a		= a;
	oParams->b		= b;
	oParams->alpha	= alpha;
	oParams->beta	= beta;
	oParams->gamma	= gamma;
	}

double
GenBetaBB(
	const tBBParams*	iParams,
	tRandomFunc			iFunc,
	void*				iData)
	
	{
	const double	a		= iParams->a,
					b		= iParams->b,
					alpha	= iParams->alpha,
					beta	= iParams->beta,
					gamma	= iParams->gamma;
					
	double r, s, t, v, w, z;
	
	do  {
	    double	u1 = ULong2Unit_zo( iFunc(iData) ),
	    		u2 = ULong2Unit_zo( iFunc(iData) );
		
		v  = beta * log(u1 / (1.0-u1)),
	    w  = a * exp(v);						// ?? Can this overflow ??
		z  = u1 * u1 * u2,
		r  = gamma * v - 1.3862944;
		s = a + r - w;
	    		
	    if (s + 2.609438 >= 5.0 * z) break;
	    t = log(z);
	    if (s > t) break;
		} while (r + alpha * log(alpha/(b+w)) < t);
	
    return iParams->mirror ? b / (b+w) : w / (b+w);   
	}

double
GenBetaBBTaus88(
	const tBBParams*	iParams,
	tTaus88Data*		iData)
	
	{
	double	a		= iParams->a,
			b		= iParams->b,
			alpha	= iParams->alpha,
			beta	= iParams->beta,
			gamma	= iParams->gamma,
			r, s, t, v, w, z;
	UInt32	s1, s2, s3;
	
	if (iData == NIL)
		iData = Taus88GetGlobals();
	Taus88Load(iData, &s1, &s2, &s3);
	
	do  {
	    double	u1 = ULong2Unit_zo( Taus88Process(&s1, &s2, &s3) ),
	    		u2 = ULong2Unit_zo( Taus88Process(&s1, &s2, &s3) );
		
		v  = beta * log(u1 / (1.0-u1)),
	    w  = a * exp(v);						// ?? Can this overflow ??
		z  = u1 * u1 * u2,
		r  = gamma * v - 1.3862944;
		s = a + r - w;
	    		
	    if (s + 2.609438 >= 5.0 * z) break;
	    t = log(z);
	    if (s > t) break;
		} while (r + alpha * log(alpha/(b+w)) < t);
	
	Taus88Store(iData, s1, s2, s3);	
	
    return iParams->mirror ? b / (b+w) : w / (b+w);   
	}


/******************************************************************************************
 *
 *	CalcBCParams(oParams, a, b)
 *	GenBetaBC(iParams, iFunc, iData);
 *	GenBetaBCTaus88(iParams, iData);
 *	
 ******************************************************************************************/

void
CalcBCParams(
	tBCParams*	oParams,
	double		a,
	double		b)
	
	{
	const double	kBCMagic1 = 1.0 / 72.0,
					kBCMagic2 = 1.0 / 24.0,
					kBCMagic3 = 7.0 / 9.0;
	
	double	alpha,
			beta,
			delta,
			k1,
			k2,
			maxExp;
	
	// 2026: a must be the larger parameter here (was the smaller one, as in algorithm BB)
	oParams->mirror = (a < b);
	if (oParams->mirror)		// swap
		{ alpha = a; a = b; b = alpha; }
	if (b < 1e-300) b = 1e-300;	// keeps 1/b finite
	
	alpha	= a + b;
	beta	= 1.0 / b;
	delta	= 1.0 + a - b;
	k1		= delta * (kBCMagic1 + kBCMagic2 * b) / (a * beta - kBCMagic3);
	k2		= 0.25 + (0.5 + 0.25 / delta) * b;
	
	maxExp	= DBL_MAX_EXP * M_LN2 - 1.0;
	if (a > 1.0) maxExp -= ceil(log(a));
	
	oParams->a		= a;
	oParams->b		= b;
	oParams->alpha	= alpha;
	oParams->beta	= beta;
//	oParams->delta	= delta;
	oParams->k1		= k1;
	oParams->k2		= k2;
	oParams->maxExp	= maxExp;
	}

double
GenBetaBC(
	const tBCParams*	iParams,
	tRandomFunc			iFunc,
	void*				iData)
	
	{
	double	u1, u2, result;
	
	do	{ 
		u1 = ULong2Unit_zo( iFunc(iData) );
		u2 = ULong2Unit_zo( iFunc(iData) );
		} while ( !BCAccept(iParams, u1, u2, &result) );
	
	return result;
	}

double
GenBetaBCTaus88(
	const tBCParams*	iParams,
	tTaus88Data*		iData)
	
	{
	double	u1, u2, result;
	UInt32	s1, s2, s3;
	
	if (iData == NIL)
		iData = Taus88GetGlobals();
	
	Taus88Load(iData, &s1, &s2, &s3);
	
	do	{ 
		u1 = ULong2Unit_zo( Taus88Process(&s1, &s2, &s3) );
		u2 = ULong2Unit_zo( Taus88Process(&s1, &s2, &s3) );
		} while ( !BCAccept(iParams, u1, u2, &result) );
	
	Taus88Store(iData, s1, s2, s3);
	
	return result;
	}

