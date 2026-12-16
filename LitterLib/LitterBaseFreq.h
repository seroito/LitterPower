/*
	File:		LitterBaseFreq.h

	Contains:	Base frequency for signal objects that iterate a map (lp.julie~, lp.fiana~).
				At one step per sample most cycles and much of the noise lie near half the
				sample rate, where they can hardly be heard. With a base frequency the map
				takes that many steps per second, and the signal runs in a straight line
				from one value to the next (or holds each value).

				Base frequency 0 (default), or one at or above the sample rate: one step per
				sample, the objects' original behaviour.

				Needs LitterReadOnce (MaxUtils.h), nothing else of the Max API.
*/

#pragma once
#ifndef LITTERBASEFREQ_H
#define LITTERBASEFREQ_H

typedef struct {
	double	freq;					// Steps per second; 0 = one per sample	(set by messages)
	long	interp;					// 0 = hold each value, else linear		(set by messages)
	double	sampleRate;				// Set by the dsp64 method
	double	phase;					// Position between two values, 0 to 1	(audio thread)
	double	from[2],				// Value before and after the current position, for the
			to[2];					// two outlets							(audio thread)
	} tLitterBaseFreq;

static inline void BaseFreqSet(tLitterBaseFreq* bf, double iFreq)
	{ bf->freq = (iFreq > 0.0) ? iFreq : 0.0; }				// Also catches NaN

	// Steps per sample for this vector, or 0.0 for "every sample". Call once per vector.
static inline double BaseFreqIncrement(const tLitterBaseFreq* bf)
	{
	double	freq	= LitterReadOnce(double, bf->freq),
			sr		= bf->sampleRate;
	return (freq > 0.0 && freq < sr) ? freq / sr : 0.0;
	}

	// The next sample takes a step, starting from these values
static inline void BaseFreqRestart(tLitterBaseFreq* bf, double iVal0, double iVal1)
	{
	bf->phase	= 1.0;
	bf->from[0]	= bf->to[0] = iVal0;
	bf->from[1]	= bf->to[1] = iVal1;
	}

static inline void BaseFreqInit(tLitterBaseFreq* bf, double iVal0, double iVal1)
	{
	bf->freq		= 0.0;
	bf->interp		= 1;
	bf->sampleRate	= 44100.0;								// Until audio is switched on
	BaseFreqRestart(bf, iVal0, iVal1);
	}

	// Once per sample: 1. if BaseFreqDue(), compute a new value and call BaseFreqPush();
	// 2. BaseFreqValue() for each outlet; 3. BaseFreqAdvance().
static inline int BaseFreqDue(tLitterBaseFreq* bf)
	{
	if (bf->phase < 1.0) return 0;
	bf->phase -= 1.0;
	return 1;
	}

static inline void BaseFreqPush(tLitterBaseFreq* bf, double iVal0, double iVal1)
	{
	bf->from[0]	= bf->to[0];	bf->to[0] = iVal0;
	bf->from[1]	= bf->to[1];	bf->to[1] = iVal1;
	}

static inline double BaseFreqValue(const tLitterBaseFreq* bf, int iOutlet, long iInterp)
	{
	return iInterp
		? bf->from[iOutlet] + (bf->to[iOutlet] - bf->from[iOutlet]) * bf->phase
		: bf->to[iOutlet];
	}

static inline void BaseFreqAdvance(tLitterBaseFreq* bf, double iIncr)
	{ bf->phase += iIncr; }

#endif	/* LITTERBASEFREQ_H */
