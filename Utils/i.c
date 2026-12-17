/*
	File:		i.c

	Contains:	Max external object producing text of I Ching oracles

	Written by:	Peter Castine

	Copyright:	© 2001-2002 Peter Castine

	Change History (most recent first):

        <11>   26–4–2006    pc      Update for new LitterLib organization.
        <10>   23–3–2006    pc      Fix problem with gCommonSym array allocation.
         <9>     26–2–05    pc      Finally kill all references to the legacy <SetUpA4.h> and
                                    <A4Stuff.h> stuff. 
                                    <A4Stuff.h> stuff. 
         <8>     28–1–04    pc      Need to #include <string.h> now that we are abandoning the
                                    micro-stdlib.
         <7>     11–1–04    pc      Update for modified LitterInit()
         <6>      8–1–04    pc      Update for Windows.
         <5>    6–7–2003    pc      Use new LitterInfo method (incl. gModDate, LitterAddClass, etc.)
         <4>  30–12–2002    pc      Add object version to IChingInfo()
         <3>  30–12–2002    pc      Use 'STR#' resource instead of faux 'Vers' resource for storing
                                    version information used at run-time.
         <2>  28–11–2002    pc      Tidy up after initial check in.
         <1>  28–11–2002    pc      Initial check in.
		10-Jul-2001:	First implementation
*/


/******************************************************************************************
 ******************************************************************************************/

#pragma mark Include Files

#include <string.h>								// all for strchr()

#include "IChingCore.h"							// #includes LitterLib.h
//#include "TrialPeriodUtils.h"
#include "Taus88.h"


#pragma mark Constants

const char	kClassName[]	= "lp.i";			// Class name

	// Indices for Assist STR# resource
enum {
	strIndexInMain		= lpStrIndexLastStandard + 1,
	strIndexInFuture,
	
	strIndexOutWisdom
	};

	const char	kGenStr[]		= "lp.i Common",	// Additional 'STR#' resources
				kTrigrams[]		= "lp.i Trigrams",
				kChienStrs[]	= "lp.i Ch’ien",
				kKanStrs[]		= "lp.i K’an",
				kKenStrs[]		= "lp.i Ken",
				kChenStrs[]		= "lp.i Chen",
				kSunStrs[]		= "lp.i Sun",
				kLiStrs[]		= "lp.i Li",
				kKunStrs[]		= "lp.i K’un",
				kTuiStrs[]		= "lp.i Tui";
	// Indicies for Common texts STR# Resource
	// These are also used as indices into the gCommonSym array.
	// The gCommonSym[0] will be gensym("list"), which must be hardwaried.
	// This has the advantage that we can use the same (unit-based) indices for
	// the STR# resource as we use for the (zero-based) array of symbols.
enum CommonSymbols {
	csResID			= 17516,		// Only Resource accessed by ID in this external!
									// Probably the only resID used in the entire LP Package	
	csTriAbove		= 1,
	csTriBelow,
	csTriUpMid,
	csTriLoMid,
	csGovRuler,
	csConRuler,
	csJudge,
	csImage,
	csTheLines,
	csNoRulers,
	csSix,
	csNine,
	csLineBottom,
	csLine2,
	csLine3,
	csLine4,
	csLine5,
	csLineTop,
	csMeans,
	csFuture,
	
	csCount		= csFuture
	};

	// Offsets for hexagram informaion in STR# resource,
	// relative to first entry for the hexagram
enum HexagramInfoOffsets {
	offOrigName		= 0,
	offTransName,
	offJudgement,
	offImage,
	offOverflow,					// Used when one of the components is longer than
									// the 255 char limit for 'STR#' resources 
	offLineBottom,					// Will probably not need higher than bottom line
	offLine2,
	offLine3,
	offLine4,
	offLine5,
	offLineTop,
	
	offsetsPerHexagram = offLineTop + 1
	};

enum TrigramOptions {
	tOptsNone		= 0,			// Never send trigrams
	tOptsMain,						// Top and bottom trigrams
	tOptsAll						// Also include upper and lower middle trigrams
	};
	
enum LineOptions {
	lOptsNone		= 0,			// Never send texts of line oracles
	lOptsChange,					// Send texts of changing lines
	lOptsGov,						// Send texts of governing lines only
	lOptsAll						// Send texts of all lines.
	};

const Byte	kStrExtensionChar	= '+',
			kMaxNewlineChar		= ',';

#pragma mark Type Definitions

typedef enum LineOptions	eLineOpts;
typedef enum TrigramOptions	eTriOpts;
typedef enum CommonSymbols	eCommonSyms;


#pragma mark Object Structure

typedef struct {
	LITTER_CORE_OBJECT(t_object, coreObject);
	tTaus88Data		tausData;			// Private random number generator
	
	int			mainHex,			// Stash input hexagrams here.
				futureHex;			// Valid range is [1 .. 64] only.
									// 0 in future indicates no change
									// 0 in main indicates silence.
										
	Boolean		bangResets		: 1,
				hexNumInName	: 1,
				origName		: 1,
				transName		: 1,
				rulers			: 1,
				image			: 1,
				judgements		: 1;
	
	// These were 2-bit fields. Microsoft's compiler takes enum bit fields as signed, so the
	// value 2 read back as -2 on Windows: "trigrams 2" left out the middle trigrams, and
	// "lines 2" sent all lines instead of the governing ones (fixed 2026-12-17).
	eTriOpts	triOpts;
	eLineOpts	lineOpts;
	} objIChing;


#pragma mark Global Variables

	tStrListPtr	gChingStrings[9]	= {NIL, NIL, NIL, NIL, NIL, NIL, NIL, NIL, NIL};

t_symbol*		gCommonSym[csCount + 1]	= {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};


#pragma mark -

/*****************************  I M P L E M E N T A T I O N  ******************************/

#pragma mark Utility Functions

static inline void
IChingGetResourceString(char oBuf[], short iResID, int iIndex)
	{ LitterGetCStringFromStrList(oBuf, gChingStrings[iResID], iIndex); }

#pragma mark -
#pragma mark Class Message Handlers

/******************************************************************************************
 *
 *	IChingNew(iOracle)
 *
 ******************************************************************************************/

static void*
IChingNew(
	long	iMain,
	long	iFuture)
	
	{
	objIChing*	me			= NIL;
	
	// Hexagram numbers outside 1 .. 64 count as "not given"
	if (iMain < 1 || 64 < iMain)		iMain = 0;
	if (iFuture < 1 || 64 < iFuture)	iFuture = 0;
	
	//
	// Let Max allocate us, our outlets, and additional inlets
	//
	me = object_alloc(gObjectClass);
	if (me != NIL)
		Taus88Seed(&me->tausData, 0);		// Seed from clock, address etc.
		if (me == NIL) goto punt;
	
	// One additional inlet
	intin(me, 1);

	// One outlet, accessed through me->coreObject.o_outlet
	listout(me);
	
	// Initialize object. A lot of stuff is hard-wired
	me->bangResets		= iMain == 0;
	me->mainHex			= iMain;
	me->futureHex		= iFuture;
	me->hexNumInName	= true;
	me->origName		= true;
	me->transName		= true;
	me->rulers			= true;
	me->image			= true;
	me->judgements		= true;
	me->lineOpts		= lOptsChange;
	me->triOpts			= tOptsMain;
	
	//
	// Function return
	//
punt:
	return me;
	}

#pragma mark -
#pragma mark Auxiliary Methods

/******************************************************************************************
 *
 *	DoWisdomOut(me)
 *
 ******************************************************************************************/

	static voidPtr WisdomOutCore(voidPtr iOutlet, char iCStr[])
		{
		voidPtr	noProblem;						// Follow on the SDK convention that
												// non-NIL means "everything OK"
		char*	curLine = iCStr;
		
		do {
			// Check if there is a linebreak character and get a pointer to it.
			char*	nextLine = strchr(curLine, '\r');
//			t_atom	lineAsAtom;
			
			if (nextLine != NIL) {
				*nextLine++ = '\0';
				}
			
			//SetSym(&lineAsAtom, gensym(curLine));
			//noProblem = outlet_list(iOutlet, NIL, 1, &lineAsAtom);
			noProblem = outlet_anything(iOutlet, gensym(curLine), 0, NIL);
			
			curLine = nextLine;
			} while (curLine != NIL && noProblem);
		
		return noProblem;
		}

static void*
WisdomOut(
	void* iOutlet,
	short iHouseID,
	short iBaseIndex,
	short iOffset)
	
	{
	void*		noProblem;					// Follow on the SDK convention that
											// non-NIL means "everything OK"
	char		theStr[kMaxResourceStrSize];

	Boolean		useOverflow	= false;
	long		len;
			
	IChingGetResourceString(theStr, iHouseID, iBaseIndex + iOffset);
//	GetIndCString(theStr, iResID, iBaseIndex + iOffset);
	len = (long) strlen(theStr);
	if (len > 0 && theStr[len-1] == kStrExtensionChar) {
		useOverflow = true;
		theStr[len-1] = '\0';
		}
	
	noProblem = WisdomOutCore(iOutlet, theStr);
	if (!noProblem) goto punt;
	
	if (useOverflow) {
		IChingGetResourceString(theStr, iHouseID, iBaseIndex + offOverflow);
//		GetIndCString(theStr, iResID, iBaseIndex + offOverflow);
		noProblem = WisdomOutCore(iOutlet, theStr);
		if (!noProblem) goto punt;
		}
	
	noProblem = outlet_anything(iOutlet, gCommonSym[csNoRulers], 0, NIL);
	
punt:
	return noProblem;
	}

/******************************************************************************************
 *
 *	TrigramOut(iOutlet, iSymIndex, iTrigram)
 *	
 ******************************************************************************************/

static voidPtr
TrigramOut(
	voidPtr		iOutlet,
	eCommonSyms iSymIndex,
	eTrigram	iTrigram)
	
	{
	char	theStr[kMaxResourceStrSize];
	short	strIndex;
	t_atom	AtomVec[3];				// Hardwired to three symbols: position,
									// Original Trigram name, and translation
	
	// 1: Position
	SetSym(AtomVec, gCommonSym[iSymIndex]);
	
	// 2: Trigram name
	strIndex = 2 * iTrigram - 1;
	IChingGetResourceString(theStr, 0, strIndex);
	SetSym(AtomVec + 1, gensym(theStr));
	
	// 3: Trigram meaning
	IChingGetResourceString(theStr, 0, ++strIndex);
	SetSym(AtomVec + 2, gensym(theStr));
	
	return outlet_list(iOutlet, NIL, 3, AtomVec);
	}


/******************************************************************************************
 *
 *	LineHeadOut(iOutlet, iInfo, iLineNum, iFlagRulers)
 *	
 ******************************************************************************************/

static voidPtr
LineHeadOut(
	voidPtr		iOutlet,
	tHexInfoPtr iInfo,
	int			iLineNum,
	Boolean		iFlagRulers)
	
	{
	// These strings aren't defined in the resource for vague legacy reasons.
	// Also note that they are declared const, although the qualifier has to be discarded
	// inside gensym(). 
	const char	kConRulerUTF[]	= "\342\200\242 ",
				kGovRulerUTF[]	= "\302\260 ";
	
	enum {
		AtomRulers			= 0,	// Symbolic constants for accessing the local
		AtomSixOrNine,				// vector of Atoms
		AtomLineNum,
		AtomMeans,
		
		AtomCount					// = AtomMeans + 1
		};
	
	t_symbol*		rulerSym	= gCommonSym[csNoRulers];	// Initial assumption
	eLineBits	lineBit		= 1 << (iLineNum - 1);
	t_atom		AtomVec[AtomCount];
	
	// See if we're checking for ruler lines, and adjust rulerSym as necessary
	if (iFlagRulers) {
		Boolean	hasRulers = false;
		
		if (lineBit & iInfo->con) {
			rulerSym = gensym((char*) kConRulerUTF);
			hasRulers = true;
			}
		
		if (lineBit  & iInfo->gov) {
			rulerSym = gensym((char*) kGovRulerUTF);
			hasRulers = true;
			}
		
		}
	
	// Set up t_atoms
	SetSym(	AtomVec + AtomRulers,
			rulerSym);
	SetSym(	AtomVec + AtomSixOrNine,
			gCommonSym[(iInfo->theLines & lineBit) ? csSix : csNine]);
	SetSym(	AtomVec + AtomLineNum,
			gCommonSym[iLineNum + csLineBottom - 1]);
	SetSym(	AtomVec + AtomMeans,
			gCommonSym[csMeans]);
	
	return outlet_list(iOutlet, NIL, AtomCount, AtomVec);
	}

#pragma mark -
#pragma mark Defer Time Handlers

/******************************************************************************************
 *
 *	DoNameNow(me)
 *
 ******************************************************************************************/

static void
DoNameNow(
	objIChing*	me,
	t_symbol*		sym,
	short		iArgC,						// Either 1 or 0. Take hexagram from me->main
	t_atom*		iArgV)						// unless iArgV specifies something else.
	
	{
	#pragma unused(sym)
	
	long		hexID		= 0;
	tHexInfoPtr	mainInfo;
	short		/*houseID,*/					// Which STR# to use
				offsetBase,					// Base index into GetStrInd(houseID, xxx);
				AtomCount	= 0;			// Variable number of t_atoms, three max:
	t_atom		AtomVec[3];					// number, original name, translated name.
	char		theStr[kMaxResourceStrSize];
	
	if (iArgC > 0 && iArgV->a_type == A_LONG)
		hexID = iArgV->a_w.w_long;
	if (hexID <= 0 || 64 < hexID)			// Check validity
		hexID = me->mainHex;
	if (hexID == 0) return;					// No hexagram yet: silence
	
	mainInfo	= (tHexInfoPtr) (kHexagramInfo - 1) + hexID;
//	houseID		= gChingStrResID[mainInfo->house];
	offsetBase	= (mainInfo->housePos - 1) * offsetsPerHexagram + 1;
	
	if (me->hexNumInName) {
		snprintf(theStr, sizeof(theStr), "%ld.", (long) hexID);	// Number followed by period
		SetSym(AtomVec, gensym((char*) theStr));
		AtomCount += 1;
		}
	
	if (me->origName) {
//		GetIndCString(theStr, houseID, offsetBase + offOrigName);
		IChingGetResourceString(theStr, mainInfo->house, offsetBase + offOrigName);
		SetSym(AtomVec + AtomCount++, gensym(theStr));
		}
	
	if (me->transName) {
//		GetIndCString(theStr, houseID, offsetBase + offTransName);
		IChingGetResourceString(theStr, mainInfo->house, offsetBase + offTransName);
		SetSym(AtomVec + AtomCount++, gensym(theStr));
		}
	
	if (AtomCount > 0)
		outlet_list(me->coreObject.o_outlet, NIL, AtomCount, AtomVec);
		
	}
	
/******************************************************************************************
 *
 *	DoTrigramsNow(me)
 *
 ******************************************************************************************/

static void
DoTrigramsNow(
	objIChing*	me,
	t_symbol*		sym,
	short		argc,
	t_atom		argv[])
	
	{
	#pragma unused(sym, argc, argv)
	
	eLineBits	theLines;
	voidPtr		noProblem,
				theOutlet	= me->coreObject.o_outlet;
	
	if (me->triOpts == tOptsNone || me->mainHex == 0)	// Sanity check
		return;									// ...and quick punt if it fails
	
	theLines = kHexagramInfo[me->mainHex - 1].theLines;
	
	noProblem = TrigramOut(theOutlet, csTriAbove, TopTrigram(theLines));
		if ( !noProblem ) return;
	
	if (me->triOpts == tOptsAll) {
		noProblem = TrigramOut(theOutlet, csTriUpMid, UpMidTrigram(theLines));
			if ( !noProblem ) return;
		noProblem = TrigramOut(theOutlet, csTriLoMid, LowMidTrigram(theLines));
			if ( !noProblem ) return;
		}
	
	noProblem = TrigramOut(theOutlet, csTriBelow, BottomTrigram(theLines));
		if ( !noProblem ) return;
	
	outlet_anything(theOutlet, gCommonSym[csNoRulers], 0, NIL);

	}
	
	
/******************************************************************************************
 *
 *	DoRulersNow(me)
 *
 ******************************************************************************************/

static void
DoRulersNow(
	objIChing*	me,
	t_symbol*		sym,
	short		argc,
	t_atom		argv[])
	
	{
	#pragma unused(sym, argc, argv)
	
	enum {						// Symbolic indices into t_atomVec
		AtomIntro		= 0,
		AtomRuler1Val,
		AtomRuler1Pos,
		AtomConjunction,
		AtomRuler2Val,
		AtomRuler2Pos,
		
		AtomVecSize				// = AtomRuler2Pos + 1
		};
		
	t_atom		AtomVec[AtomVecSize];
	short		AtomCount,
				curLine;
	tHexInfoPtr	hexInfo;
	eLineBits	rulingLines,
				curLineBit;
	voidPtr		noProblem;
	
	if ( !me->rulers || me->mainHex == 0 )	// Sanity check
		return;								// ... and a quick punt if it fails
	
		// Typecast here to override const qualifier, but treat as if
		// const were still in effect
	hexInfo	= (tHexInfoPtr) (kHexagramInfo - 1) + me->mainHex;
	
	rulingLines = hexInfo->con;
	if (rulingLines) {
		SetSym(AtomVec, gCommonSym[csConRuler]);
		AtomCount = 1;
		
		curLine = 1;
		curLineBit = lineBottom;
		do {
			if (rulingLines & curLineBit) {
				if (AtomCount >= AtomConjunction) {
					// This is pretty rare, so lazy us gensym()s the conjunction
					// on the fly
					SetSym(AtomVec + AtomCount++, gensym("and"));
					}
				SetSym(	AtomVec + AtomCount++,
						gCommonSym[(hexInfo->theLines & curLineBit) ? csSix : csNine]);
				SetSym(	AtomVec + AtomCount++,
						gCommonSym[curLine + csLineBottom - 1]);
				
				if ((rulingLines ^= curLineBit) == linesNone) break;
				}
			curLine		+= 1;
			curLineBit	<<= 1;
			} while (true);						// Loop terminates internally!
		
		noProblem = outlet_list(me->coreObject.o_outlet, NIL, AtomCount, AtomVec);
		if ( !noProblem) return;			// other quick punt
		}
	
	// ASSERT: rulingLines != linesNone, so execute the following unconditionally
	rulingLines = hexInfo->gov;	
	SetSym(AtomVec, gCommonSym[csGovRuler]);
	AtomCount = 1;
	
	curLine = 1;
	curLineBit = lineBottom;
	do {
		if (rulingLines & curLineBit) {
			if (AtomCount >= AtomConjunction) {
				// This is pretty rare, so lazy us gensym()s the conjunction
				// on the fly
				SetSym(AtomVec + AtomCount++, gensym("and"));
				}
			SetSym(	AtomVec + AtomCount++,
					gCommonSym[(hexInfo->theLines & curLineBit) ? csSix : csNine]);
			SetSym(	AtomVec + AtomCount++,
					gCommonSym[curLine + csLineBottom - 1]);
			
			if ((rulingLines ^= curLineBit) == linesNone) break;
			}
		curLine		+= 1;
		curLineBit	<<= 1;
		} while (true);						// Loop terminates internally!
	
	noProblem = outlet_list(me->coreObject.o_outlet, NIL, AtomCount, AtomVec);
	if ( !noProblem) return;
	
	outlet_anything(me->coreObject.o_outlet, gCommonSym[csNoRulers], 0, NIL);
	
	}
	
/******************************************************************************************
 *
 *	DoJudgementNow(me)
 *
 ******************************************************************************************/

static void
DoJudgementNow(
	objIChing*	me,
	t_symbol*		sym,
	short		iArgC,
	t_atom*		iArgV)
	
	{
	#pragma unused(sym)
	
	long		hexID		= 0;
	tHexInfoPtr	hexInfo;
	short		/*houseID,*/				// Which STR# to use
				offsetBase;				// Base index into GetStrInd(houseID, xxx);
	
	if (iArgC > 0 && iArgV->a_type == A_LONG)
		hexID = iArgV->a_w.w_long;
	if (hexID <= 0 || 64 < hexID)			// Check validity
		hexID = me->mainHex;
	if (hexID == 0) return;					// No hexagram yet: silence
	
					// Typecast here to override const qualifier, but treat as if
					// const were still in effect
	hexInfo		= (tHexInfoPtr) (kHexagramInfo - 1) + hexID;
//	houseID		= gChingStrResID[hexInfo->house];
	offsetBase	= (hexInfo->housePos - 1) * offsetsPerHexagram + 1;
	
	if (iArgC == 0)
		outlet_anything(me->coreObject.o_outlet, gCommonSym[csJudge], 0, NIL);
	WisdomOut(me->coreObject.o_outlet, hexInfo->house, offsetBase, offJudgement);
	
	}
		
		
/******************************************************************************************
 *
 *	DoImageNow(me)
 *
 ******************************************************************************************/

static void
DoImageNow(
	objIChing*	me,
	t_symbol*		sym,
	short		argc,
	t_atom		argv[])
	
	{
	#pragma unused(sym, argc, argv)
	
	tHexInfoPtr	hexInfo;
	short		/*houseID,*/				// Which STR# to use
				offsetBase;				// Base index into GetStrInd(houseID, xxx);
	
	if (me->mainHex == 0) return;			// No hexagram yet: silence
	
					// Typecast here to override const qualifier, but treat as if
					// const were still in effect
	hexInfo		= (tHexInfoPtr) (kHexagramInfo - 1) + me->mainHex;
	
//	houseID		= gChingStrResID[hexInfo->house];
	offsetBase	= (hexInfo->housePos - 1) * offsetsPerHexagram + 1;
	
	outlet_anything(me->coreObject.o_outlet, gCommonSym[csImage], 0, NIL);
//	WisdomOut(me->coreObject.o_outlet, houseID, offsetBase, offImage);
	WisdomOut(me->coreObject.o_outlet, hexInfo->house, offsetBase, offImage);
	
	}
	
	
/******************************************************************************************
 *
 *	DoLinesNow(me)
 *
 ******************************************************************************************/

static void
DoLinesNow(
	objIChing*	me,
	t_symbol*		sym,
	short		argc,
	t_atom		argv[])
	
	{
	#pragma unused(sym, argc, argv)
	
	tHexInfoPtr	mainInfo;
	short		/*houseID,*/					// Which STR# to use
				offsetBase,					// Base index into GetStrInd(houseID, xxx);
				curLine;
	eLineBits	linesToDo;
	
	if (me->mainHex == 0) return;				// No hexagram yet: silence
	
					// Typecast here to override const qualifier, but treat as if
					// const were still in effect
	mainInfo	= (tHexInfoPtr) (kHexagramInfo - 1) + me->mainHex;
	
//	houseID		= gChingStrResID[mainInfo->house];
	offsetBase	= (mainInfo->housePos - 1) * offsetsPerHexagram + 1;
	
	switch (me->lineOpts) {
		case lOptsNone:
			linesToDo = linesNone;
			break;
		
		case lOptsChange:
			// No future hexagram (0) means that no line changes. Until 2026-12-17 the entry
			// before the first one of the table was read here.
			linesToDo = (me->futureHex == 0)
							? linesNone
							: mainInfo->theLines ^ kHexagramInfo[me->futureHex - 1].theLines;
			break;
		
		case lOptsGov:
			// Special case, Send out Constituting Rulers... then Constituting Rulers
			linesToDo = mainInfo->con;
			if (linesToDo) {
				curLine = 1;
				do {
					// Until 2026-12-17 the headline was sent for every line below the ruler, too
					if (linesToDo & 0x01) {
						voidPtr noProblem =
							LineHeadOut(me->coreObject.o_outlet, mainInfo, curLine, me->rulers);
						if ( !noProblem ) return;		// Quick punt if the call fails
						
						noProblem = WisdomOut(	me->coreObject.o_outlet,
												mainInfo->house, offsetBase,
												curLine - 1 + offLineBottom);
						if ( !noProblem ) return;
						}
					
					curLine		+= 1;
					linesToDo	>>= 1;
					} while (linesToDo);
				}
			
			// ... and let normal line handling do any Ruling governers
			linesToDo = mainInfo->gov;
			break;
		
		default:
			// Must be lOptsAll
			linesToDo = lineMaskAll;
			break;
		}
	
	if (linesToDo) {
		curLine = 1;
		do {
			if (linesToDo & 0x01) {
				voidPtr noProblem =
					LineHeadOut(me->coreObject.o_outlet, mainInfo, curLine, me->rulers);
				if ( !noProblem ) return;
				
				noProblem = WisdomOut(	me->coreObject.o_outlet,
//									houseID, offsetBase,
									mainInfo->house, offsetBase,
									curLine - 1 + offLineBottom);
				if ( !noProblem ) return;					
				}
			curLine		+= 1;
			linesToDo	>>= 1;
			} while (linesToDo);
		}
		
	}

/******************************************************************************************
 *
 *	IChingDoBang(me)
 *
 ******************************************************************************************/

static void
IChingDoBang(
	objIChing*	me,
	t_symbol*		sym,
	short		argc,
	t_atom		argv[])
	
	{
	#pragma unused(sym, argc, argv)
	
	DoNameNow(me, NIL, 0, NIL);
	DoTrigramsNow(me, NIL, 0, NIL);
	DoRulersNow(me, NIL, 0, NIL);
	DoJudgementNow(me, NIL, 0, NIL);
	DoImageNow(me, NIL, 0, NIL);
	DoLinesNow(me, NIL, 0, NIL);
	
	if (me->futureHex != 0 && me->futureHex != me->mainHex) {
		t_atom	theParam;
		SetLong(&theParam, me->futureHex);
		
		outlet_anything(me->coreObject.o_outlet, gCommonSym[csFuture], 0, NIL);
		DoNameNow(me, NIL, 1, &theParam);
		DoJudgementNow(me, NIL, 1, &theParam);
		}
	
	}

#pragma mark -
#pragma mark Object Message Handlers

/******************************************************************************************
 *
 *	IChingBang(me)
 *
 ******************************************************************************************/

static void
IChingBang(
	objIChing* me)
	
	{
	
	if (me->bangResets || me->mainHex == 0) {
		tOracle theOracle;
		ThrowSticks(&me->tausData, &theOracle);
		me->mainHex		= theOracle.mainHexagram;
		me->futureHex	= theOracle.futureHexagram;
		}
	
	defer(me, (method) IChingDoBang, NIL, 0, NIL);
	
	}

static void
IChingPresent(
	objIChing*	me,
	long		iHex)
	
	{
	
	if (0 < iHex && iHex <= 64) {
		me->mainHex = iHex;
		defer(me, (method) IChingDoBang, NIL, 0, NIL);
		}
	
	}

static void
IChingFuture(
	objIChing*	me,
	long		iHex)
	{
	if (0 < iHex && iHex <= 64) {
		me->futureHex = iHex;
		}
	}

static void
IChingName(
	objIChing*	me,
	long		iOptFlags)
	
	{
	enum {
		optNone			= 0x00,
		
		optNumber		= 0x01,
		optOrigName		= 0x02,
		optTransName	= 0x04,
		
		optMask			= 0x07
		};
	
	
	iOptFlags &= optMask;
	
	if (iOptFlags != optNone) {
		me->hexNumInName	= (iOptFlags & optNumber) != 0;
		me->origName		= (iOptFlags & optOrigName) != 0;
		me->transName		= (iOptFlags & optTransName) != 0;
		}
	
	defer(me, (method) DoNameNow, NIL, 0, NIL);
	
	}

static void
IChingTrigrams(
	objIChing*	me,
	long		iOpts)
	
	{
	
	if (iOpts == -1)
		iOpts = tOptsAll;
	
	if (0 < iOpts && iOpts <= tOptsAll)
		me->triOpts = iOpts;
	
	defer(me, (method) DoTrigramsNow, NIL, 0, NIL);
	
	}

static void
IChingRulers(
	objIChing* me)
	
	{
	
	me->rulers = true;
	
	defer(me, (method) DoRulersNow, NIL, 0, NIL);
	
	}

static void
IChingImage(
	objIChing* me)
	
	{
	
	me->image = true;
	
	defer(me, (method) DoImageNow, NIL, 0, NIL);
	
	}
		
static void
IChingJudgement(
	objIChing* me)
	
	{
	
	me->judgements = true;
	
	defer(me, (method) DoJudgementNow, NIL, 0, NIL);
	
	}

static void
IChingLines(
	objIChing*	me,
	long		iOpts)
	
	{
	
	if (iOpts == -1)
		iOpts = lOptsAll;
	
	if (0 < iOpts && iOpts <= lOptsAll)
		me->lineOpts = iOpts;
	
	defer(me, (method) DoLinesNow, NIL, 0, NIL);
	
	}

/******************************************************************************************
 *
 *	IChingSet(me, iSource)
 *
 ******************************************************************************************/

static void
IChingSet(
	objIChing*	me,
	long		iMain,
	long		iFuture)
	
	{
	
	if (0 < iMain && iMain <= 64)
		me->mainHex = iMain;
	if (0 < iFuture && iFuture <= 64)
		me->futureHex = iFuture;
	
	}


/******************************************************************************************
 *
 *	IChingTattle(me)
 *
 ******************************************************************************************/

static void
IChingTattle(
	objIChing* me)
	
	{
	
	post("%s state:", kClassName);
	post("  Current Main Hexagram: %d", me->mainHex);
	post("  Current Future Hexagram: %d", me->futureHex);
	post("  Bang resets: %s", me->bangResets ? "yes" : "no");
	post("  Include Hexagram Number with Name: %s", me->hexNumInName ? "yes" : "no");
	post("  Include Original Name: %s", me->origName ? "yes" : "no");
	post("  Include Translated Name: %s", me->transName ? "yes" : "no");
	post("  Indicate ruling lines: %s", me->rulers ? "yes" : "no");
	post("  Include image: %s", me->image ? "yes" : "no");
	post("  Include judgements: %s", me->judgements ? "yes" : "no");
	post("  Trigram Options: %d", (int) me->triOpts);
	post("  Line Options: %d", (int) me->lineOpts);
	
	}

/******************************************************************************************
 *
 *	IChingAssist
 *	IChingInfo(me)
 *
 ******************************************************************************************/

static void IChingAssist(objIChing* me, void* box, long iDir, long iArgNum, char* oDestCStr)
	{
	#pragma unused(me, box)
	
	LitterAssist(iDir, iArgNum, strIndexInMain, strIndexOutWisdom, oDestCStr);
	}

static void IChingInfo(objIChing* me)
	{ LitterInfo(kClassName, &me->coreObject, (method) IChingTattle); }


#pragma mark -

/******************************************************************************************
 *
 *	main()
 *	
 *	Standard Max External Object Entry Point Function
 *	
 ******************************************************************************************/


void ext_main(void* r)
	
	{
	const tTypeList myArgTypes = {
						A_DEFLONG,			// Two arguments:	1. Initial Main Hexagram
						A_DEFLONG,			// 					2. Initial Future Hexagram
						A_NOTHING
						};
	
	short	symIndex;
	
	//LITTER_CHECKTIMEOUT(kClassName);
	t_class *c;
	tStrListPtr	commonStrings;
	
	// Standard Max class setup
	LitterSetupClass(	kClassName,
						sizeof(objIChing),				// Class object size
						LitterCalcOffset(objIChing),	// Magic "Obex" Calculation
						(method) IChingNew,				// Instance creation function
						NIL,							// No custom deallocation function
						NIL,							// No menu function
						myArgTypes);					// See above
	c = gObjectClass;

	// Messages
	class_addmethod(c, (method) IChingBang, "bang", 0);
	class_addmethod(c, (method) IChingPresent, "int", A_LONG, 0);
	class_addmethod(c, (method) IChingFuture,	"in1",			A_LONG, 0);
	class_addmethod(c, (method) IChingSet,		"set",			A_LONG, A_DEFLONG, 0);
	class_addmethod(c, (method) IChingName,		"name",			A_DEFLONG, 0);
	class_addmethod(c, (method) IChingTrigrams,	"trigrams",		A_DEFLONG, 0);
	class_addmethod(c, (method) IChingJudgement,"judgement", 0);
	class_addmethod(c, (method) IChingImage,	"image", 0);
	class_addmethod(c, (method) IChingLines,	"lines",		A_DEFLONG, 0);
	
	class_addmethod(c, (method) IChingTattle,	"tattle", A_NOTHING, 0);
	class_addmethod(c, (method) IChingTattle,	"dblclick", A_CANT, 0);
	class_addmethod(c, (method) IChingAssist,	"assist", A_CANT, 0);
	class_addmethod(c, (method) IChingInfo,		"info", A_CANT, 0);
	
	// Generate common symbols we use a lot
	commonStrings = LitterCopyStrListResourceByName(kGenStr);
	for (symIndex = csCount; symIndex > 0; symIndex -= 1) {
		char cStr[kMaxResourceStrSize];
		
		LitterGetCStringFromStrList(cStr, commonStrings, symIndex);
		gCommonSym[symIndex] = gensym((char*) cStr);
		}
	gCommonSym[0] = gensym("list");
	
	// Locate the string lists with the texts for the trigrams and the eight houses
	gChingStrings[0] = LitterCopyStrListResourceByName(kTrigrams);
	gChingStrings[1] = LitterCopyStrListResourceByName(kChienStrs);
	gChingStrings[2] = LitterCopyStrListResourceByName(kKanStrs);
	gChingStrings[3] = LitterCopyStrListResourceByName(kKenStrs);
	gChingStrings[4] = LitterCopyStrListResourceByName(kChenStrs);
	gChingStrings[5] = LitterCopyStrListResourceByName(kSunStrs);
	gChingStrings[6] = LitterCopyStrListResourceByName(kLiStrs);
	gChingStrings[7] = LitterCopyStrListResourceByName(kKunStrs);
	gChingStrings[8] = LitterCopyStrListResourceByName(kTuiStrs);
	
	// Initialize Litter Library
	LitterInit(kClassName, 0);
	Taus88Init();

	}

