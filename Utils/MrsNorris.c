/*
	File:		MrsNorris.c

	Contains:	Checks that Max patcher windows follow "The Rules"
				Loads a patch once only.
				If the patch is already open, brings it to the front.

	Written by:	Peter Castine

	Copyright:	© 2006 Peter Castine

	Change History (most recent first):

         <2>      8–6–06    pc      Modified a variable name to make it more readable. In the end
                                    that was all.
         <1>   26–4–2006    pc      first checked in.
*/


/******************************************************************************************
 ******************************************************************************************/

#pragma mark Include Files

#include "LitterLib.h"			// Also #includes MaxUtils.h, ext.h
#include "jpatcher_api.h"		// 2026: window rectangles and displays
//#include "TrialPeriodUtils.h"
#include <string.h>		// We use strncmp()




#pragma mark Constants

const char*	kClassName		= "lp.mrsnorris";			// Class name


	// Indices for STR# resource
enum {
	strIndexInLeft		= lpStrIndexLastStandard + 1,
	strIndexOutLeft,
	
	strIndexHelpPath4,									// Help folder moved in Max 5
	strIndexHelpPath5,
	strIndexHelpSuffix4,
	strIndexHelpSuffix5,
	strIndexExtrasSubDir,
	strIndexProOverview4,
	strIndexStarterOverview4,
	strIndexProOverview5,
	strIndexStarterOverview5
	};


#pragma mark Object Structure

typedef struct {
	t_object		coreObject;
	t_object*		patcher;			// 2026: the patcher we live in
	t_symbol*		filename;
	short		searchDir;
	Boolean		helpSuffix,
				recurse,
				isOverview;
	} objMrsNorris;


#pragma mark Global Variables


static SymbolPtr	gSymLPO			= NIL,
					gSymOverview	= NIL;
static short		gOverviewDir	= 0,
					gHelpDir		= 0;


#pragma mark Function Prototypes

	// Class message functions
void*	MrsNorrisNew(t_symbol*, long);

	// Object message functions
static void MrsNorrisBang	(objMrsNorris*);
static void MrsNorrisOpen	(objMrsNorris*, t_symbol*, long, t_atom*);
static void MrsNorrisSet	(objMrsNorris*, t_symbol*, long);
static void MrsNorrisLoad	(objMrsNorris*, t_symbol*);
static void MrsNorrisHelp	(objMrsNorris*, t_symbol*);
static void MrsNorrisLPO	(objMrsNorris*);
static void MrsNorrisFront	(objMrsNorris*);

static void	MrsNorrisTattle	(objMrsNorris*);
static void MrsNorrisAssist	(objMrsNorris*, void*, long, long, char*);
static void MrsNorrisInfo	(objMrsNorris*);




#pragma mark -
/*****************************  I M P L E M E N T A T I O N  ******************************/

#pragma mark -

/******************************************************************************************
 *
 *	main()
 *	
 *	Standard Max/MSP External Object Entry Point Function
 *	
 ******************************************************************************************/

	static Boolean SearchForFile(char ioName[])
		{
		short		pathID		= 0;
		t_fourcc	fTypeOut	= 0;
		
		if (locatefile_extended(ioName, &pathID, &fTypeOut, NIL, 0) != 0)
			return false;
		
		gSymOverview	= gensym(ioName);
		gOverviewDir	= pathID;
		
		return true;
		}

	static void InitializeGlobals(void)
		{
		// Help files are found through the Max search path these days (the package's
		// help folder is part of it), so there is no special help directory any more.
		// Look for the overview patcher: current file names first, then the Max 4 names.
		static const short kOverviewNames[] = {	strIndexProOverview5,
												strIndexStarterOverview5,
												strIndexProOverview4,
												strIndexStarterOverview4 };
		char 	filename[kMaxResourceStrSize];
		int		i;
		
		gHelpDir = 0;
		
		for (i = 0; i < 4; i += 1) {
			LitterGetIndString(kOverviewNames[i], filename);
			if (SearchForFile(filename)) return;
			}
		
		// Not finding the overview is only a problem if somebody asks for it;
		// MrsNorrisBang() will complain then.
		}


void ext_main(void* r)
	
	{
	//LITTER_CHECKTIMEOUT(kClassName);
        t_class *c;
	
	// Standard Max/MSP initialization mantra
	c = class_new(	kClassName,				// Pointer to our class definition
			(method) MrsNorrisNew,		// Instance creation function
			NIL,						// Default deallocation function
			sizeof(objMrsNorris),		// Class object size
			NIL,						// No menu function
			A_DEFSYM,					// Optional arguments:	1. patch filename
			A_DEFLONG,					//						2. Search in max-help/ ?
			0);	
	
	// Messages
	class_addmethod(c, (method) MrsNorrisBang, "bang", 0);
	class_addmethod(c, (method) MrsNorrisLoad,	"load",		A_SYM, 0);
	class_addmethod(c, (method) MrsNorrisHelp,	"help",		A_SYM, 0);
	class_addmethod(c, (method) MrsNorrisLPO,		"lpo",		A_NOTHING);
	class_addmethod(c, (method) MrsNorrisSet,		"set",		A_SYM, A_DEFLONG, 0);
	class_addmethod(c, (method) MrsNorrisFront,	"front",	A_NOTHING);
	class_addmethod(c, (method) MrsNorrisFront,	"place",	A_NOTHING);
	class_addmethod(c, (method) MrsNorrisTattle,	"dblclick",	A_CANT, 0);
	class_addmethod(c, (method) MrsNorrisTattle,	"tattle",	A_NOTHING);
	class_addmethod(c, (method) MrsNorrisAssist,	"assist",	A_CANT, 0);
	class_addmethod(c, (method) MrsNorrisInfo,	"info",		A_CANT, 0);
	
	// Initialize Litter Library
	//LitterInit(kClassName, 0);
	
	// Initialize global symbols
	gSymLPO = gensym("lpo");
	gObjectClass = c;
	InitializeGlobals();				// Initializes gSymOverview and gOverviewDir
	
	// Initialize Litter Library
	LitterInit(kClassName, 0);
	
	}

#pragma mark -
#pragma mark Class Message Handlers

/******************************************************************************************
 *
 *	MrsNorrisNew(iName, iHelp)
 *	
 ******************************************************************************************/

void*
MrsNorrisNew(
	t_symbol*	iName,
	long	iHelp)
	
	{
	objMrsNorris*	me	= object_alloc(gObjectClass);
	
	if (me != NIL) {
		me->patcher = NIL;
		object_obex_lookup(me, gensym("#P"), &me->patcher);
		MrsNorrisSet(me, iName, iHelp);
			// Currently only need  outlet for vers message
			// Access through me->coreObject.o_outlet
		outlet_new (me, NIL);
		}
	
	return me;
	}

#pragma mark -
#pragma mark Object Message Handlers

/******************************************************************************************
 *
 *	MrsNorrisBang(me)
 *	MrsNorrisLoad(me, iName)
 *	
 ******************************************************************************************/

	// 2026 (user's request): a window opened by lp.mrsnorris goes to the display of the
	// window it was opened from (overview, See-also menus, title link), also with two or
	// three monitors. Max itself opens every patcher at the position saved in its file,
	// which is on the main display.
	
	// The patcher that owns the window p is shown in: p itself if it has a view, else the
	// nearest parent with one (a closed subpatcher such as p confer has none); for a tab,
	// the patcher of the window's top view.
	static t_object* WindowPatcher(t_object* p)
		{
		while (p != NIL) {
			t_object* view = jpatcher_get_firstview(p);
			if (view != NIL) {
				t_object*	top = patcherview_get_topview(view);
				t_object*	tp	= (top != NIL) ? patcherview_get_patcher(top) : NIL;
				return (tp != NIL) ? tp : p;
				}
			p = jpatcher_get_parentpatcher(p);
			}
		return NIL;
		}
	
	static Boolean SameRect(const t_rect* a, const t_rect* b)
		{ return a->x == b->x && a->y == b->y && a->width == b->width && a->height == b->height; }
	
	// Move the window of patcher iWin to the display that holds the middle of iFrom's title
	// area, keeping its offset from the display's top left corner (as saved in the file) and
	// making it smaller if it does not fit. Nothing happens if both are on the same display.
	static void MoveToDisplayOf(t_object* iWin, const t_rect* iFrom)
		{
		const double	kMargin = 40.0;
		t_rect	r, src, dst;
		t_pt	pt;
		
		if (iWin == NIL || jpatcher_get_rect(iWin, &r) != MAX_ERR_NONE)
			return;
		pt.x = iFrom->x + 0.5 * iFrom->width;
		pt.y = iFrom->y + 10.0;
		jmonitor_getdisplayrect_forpoint(1, pt, &dst);
		pt.x = r.x + 10.0;
		pt.y = r.y + 10.0;
		jmonitor_getdisplayrect_forpoint(1, pt, &src);
		if (SameRect(&src, &dst) || dst.width < kMargin || dst.height < kMargin)
			return;
		
		r.x = dst.x + (r.x - src.x);
		r.y = dst.y + (r.y - src.y);
		if (r.width  > dst.width  - kMargin) r.width  = dst.width  - kMargin;
		if (r.height > dst.height - kMargin) r.height = dst.height - kMargin;
		if (r.x + r.width  > dst.x + dst.width)  r.x = dst.x + dst.width  - r.width;
		if (r.y + r.height > dst.y + dst.height) r.y = dst.y + dst.height - r.height;
		if (r.x < dst.x) r.x = dst.x;
		if (r.y < dst.y) r.y = dst.y;
		jpatcher_set_rect(iWin, &r);
		}
	
	// 2026: opening a patcher (and changing the default search path) must happen in the
	// main thread. A bang can come from the scheduler thread (Overdrive) or the audio
	// thread (Scheduler in Audio Interrupt), so MrsNorrisBang() hands the work to
	// MrsNorrisOpen() with defer_low(). The file name and search settings travel with
	// the deferred call, so two quick load messages open both files.
	// The rectangle of the calling window travels with it too (openArgHasRect = 0: unknown).
	enum { openArgSearchDir = 0, openArgHelpSuffix, openArgRecurse,
		   openArgHasRect, openArgX, openArgY, openArgW, openArgH, openArgCount };

void
MrsNorrisBang(
	objMrsNorris*	me)
	
	{
	t_atom	args[openArgCount];
	
	if (me->filename == NIL || me->filename->s_name[0] == '\0') {
		if (me->isOverview)
			 error("%s: could not find Litter Power overview patcher", kClassName);
		else error("%s: no file specified", kClassName);
		return;
		}
	
	atom_setlong(&args[openArgSearchDir],	me->searchDir);
	atom_setlong(&args[openArgHelpSuffix],	me->helpSuffix);
	atom_setlong(&args[openArgRecurse],		me->recurse);
	atom_setlong(&args[openArgHasRect],		0);
	atom_setfloat(&args[openArgX], 0.0); atom_setfloat(&args[openArgY], 0.0);
	atom_setfloat(&args[openArgW], 0.0); atom_setfloat(&args[openArgH], 0.0);
	if (systhread_ismainthread()) {
		// Clicks arrive in the main thread; from other threads we do not touch patchers
		t_object*	win = WindowPatcher(me->patcher);
		t_rect		r;
		if (win != NIL && jpatcher_get_rect(win, &r) == MAX_ERR_NONE) {
			atom_setlong(&args[openArgHasRect], 1);
			atom_setfloat(&args[openArgX], r.x); atom_setfloat(&args[openArgY], r.y);
			atom_setfloat(&args[openArgW], r.width); atom_setfloat(&args[openArgH], r.height);
			}
		}
	defer_low(me, (method) MrsNorrisOpen, me->filename, openArgCount, args);
	}

static void
MrsNorrisOpen(
	objMrsNorris*	me,
	t_symbol*		iFilename,
	long			iArgC,
	t_atom*			iArgV)
	
	{
	#pragma unused(me)
	// Do not use me here: the object may have been deleted before the deferred call runs.
	
	char	name[kMaxResourceStrSize];
	short	oldPath		= 0;
	void*	loadResult	= NIL;
	short	searchDir	= 0;
	Boolean	helpSuffix	= false,
			recurse		= false;
	
	if (iFilename == NIL || iArgC < openArgCount)
		return;
	
	searchDir	= (short) atom_getlong(&iArgV[openArgSearchDir]);
	helpSuffix	= atom_getlong(&iArgV[openArgHelpSuffix]) != 0;
	recurse		= atom_getlong(&iArgV[openArgRecurse]) != 0;
	
	strncpy(name, iFilename->s_name, kMaxResourceStrLen);
	name[kMaxResourceStrLen] = '\0';
	
	// (Under Max 4 we first looked for an already open window with this name and brought
	// it to the front. Max does that by itself now when a file is opened twice.)
	
	if (searchDir != 0) {
		oldPath = path_getdefault();
		path_setdefault(searchDir, recurse);
		}
		
	if (helpSuffix) {
		char	helpSuffix[kMaxResourceStrSize],
				helpFileName[2 * kMaxResourceStrSize];
		
		// Try the current help file suffix first, then the Max 4 suffix
		LitterGetIndString(strIndexHelpSuffix5, helpSuffix);
		strcpy(helpFileName, name);
		strcat(helpFileName, helpSuffix);
		loadResult = stringload(helpFileName);
		
		if (loadResult == NIL) {
			LitterGetIndString(strIndexHelpSuffix4, helpSuffix);
			strcpy(helpFileName, name);
			strcat(helpFileName, helpSuffix);
			loadResult = stringload(helpFileName);
			}
		
		if (loadResult == NIL) {
			error("%s: no help available for %s", kClassName, name);
			}
		}
	
	else {
		loadResult = stringload(name);
		if (loadResult == NIL) {
			error("%s: not found: %s", kClassName, name);
			}
		}
	
	if (searchDir != 0) path_setdefault(oldPath, false);
	
	if (loadResult != NIL && atom_getlong(&iArgV[openArgHasRect]) != 0
			&& object_classname(loadResult) == gensym("jpatcher")) {
		t_rect from;
		from.x		= atom_getfloat(&iArgV[openArgX]);
		from.y		= atom_getfloat(&iArgV[openArgY]);
		from.width	= atom_getfloat(&iArgV[openArgW]);
		from.height	= atom_getfloat(&iArgV[openArgH]);
		MoveToDisplayOf((t_object*) loadResult, &from);
		}
	
	}

void MrsNorrisSet(objMrsNorris* me, t_symbol* iName, long iHelp)
	{
		
	me->isOverview = (iName == gSymLPO);
	
	if (iName == gSymLPO) {
		// Special case. Use the Overview file Mrs. Norris found at launch time
		me->filename	= gSymOverview;
		me->searchDir	= gOverviewDir;
		me->helpSuffix	= false;
		me->recurse		= false;
		}
	
	else if (iHelp == 0) {
		// We will use standard search path and the filename as-is
		me->filename	= iName;
		me->searchDir	= 0;
		me->helpSuffix	= false;
		me->recurse		= false;			// This value is ignored in this case
		}
	
	else {
		me->filename	= iName;
		me->searchDir	= gHelpDir;
		me->helpSuffix	= true;
		me->recurse		= true;
		}
	
	}

void MrsNorrisLoad(objMrsNorris* me, t_symbol* iName)
	{ MrsNorrisSet(me, iName, 0); MrsNorrisBang(me); }

void MrsNorrisHelp(objMrsNorris* me, t_symbol* iName)
	{ MrsNorrisSet(me, iName, 1); MrsNorrisBang(me); }

void MrsNorrisLPO(objMrsNorris* me)
	{ MrsNorrisSet(me, gSymLPO, 0); MrsNorrisBang(me); }

	// 2026: "front" (or "place") puts the window of the patcher lp.mrsnorris sits in on the
	// display of the window it belongs to (its parent's). Used next to thispatcher in the
	// subpatchers that open as windows of their own ("What's in a Name?", bibliographies,
	// License); it does not bring the window to the front itself.
void MrsNorrisFront(objMrsNorris* me)
	{
	t_object*	parentWin;
	t_rect		from;
	
	if (!systhread_ismainthread()) {
		defer_low(me, (method) MrsNorrisFront, NIL, 0, NIL);
		return;
		}
	if (me->patcher == NIL)
		return;
	parentWin = WindowPatcher(jpatcher_get_parentpatcher(me->patcher));
	if (parentWin != NIL && jpatcher_get_rect(parentWin, &from) == MAX_ERR_NONE)
		MoveToDisplayOf(me->patcher, &from);
	}


/******************************************************************************************
 *
 *	MrsNorrisTattle(me)
 *	MrsNorrisAssist
 *	MrsNorrisInfo(me)
 *
 *	Post state information
 *
 ******************************************************************************************/

void
MrsNorrisTattle(
	objMrsNorris* me)
	
	{
	
	post("%s state",
			kClassName);
	post("  will open patcher named %s", 
			(me->filename != NIL) ? me->filename->s_name : "");
	post("  search in directory %ld", (long) me->searchDir);
	post("  recursive search: %s", (me->recurse) ? "ON" : "off");

	}


void MrsNorrisAssist(objMrsNorris* me, void* iBox, long iDir, long iArgNum, char* oCStr)
	{
	#pragma unused(me, iBox)
	
	LitterAssist(iDir, iArgNum, strIndexInLeft, strIndexOutLeft, oCStr);
	}

void MrsNorrisInfo(objMrsNorris* me)
	{ LitterInfo(kClassName, &me->coreObject, (method) MrsNorrisTattle); }

	
