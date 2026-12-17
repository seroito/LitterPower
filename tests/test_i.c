// object: lp.i
/*
 *	lp.i: no hexagram yet = silence, no future hexagram = no changing lines (the author's
 *	comment in the object structure). Until 2026-12-17 both read the entry before the first one
 *	of the hexagram table. Also all 64 hexagrams with every option. Found with AddressSanitizer:
 *	run_tests.py --sanitize i
 */
#include <unistd.h>
#include "lptest.h"
#include "Utils/i.c"
#include "objrun.h"

extern char gLPSent[65536];

static const char* Send(objIChing* me, const char* name, double v)
	{
	gLPSent[0] = 0;
	if (lpFindMethod(name)->type == 0) ((void (*)(void*)) lpMethod(name))(me);
	else lpSendNumber(me, name, v);
	return gLPSent;
	}

static int Count(const char* text, const char* what)
	{
	int n = 0;
	while ((text = strstr(text, what)) != NULL) { n += 1; text += strlen(what); }
	return n;
	}

int main(void)
	{
	static const char* kAsk[] = { "name", "trigrams", "judgement", "image", "lines" };
	objIChing*	me;
	static const char means[] = "list ";	// Only the headline of a line is sent as a list
	int			i, k, bad[] = { 0, -1, 65, 100000 };
	
	alarm(60);								// The old code never came back from lp.i 65 and a bang
	ext_main(NULL);
	
	// 1. Nothing known yet: silence
	for (i = 0; i < 5; i += 1) {
		me = (objIChing*) IChingNew(0, 0);
		CHECK(Send(me, kAsk[i], 1)[0] == 0, "%s without a hexagram sent: %s", kAsk[i], gLPSent);
		}
	// 2. Creation arguments outside 1 .. 64 count as not given; a bang then throws an oracle
	for (i = 0; i < 4; i += 1) {
		me = (objIChing*) IChingNew(bad[i], bad[i]);
		CHECK(me->mainHex == 0 && me->futureHex == 0 && me->bangResets, "lp.i %d: %d %d", bad[i], me->mainHex, me->futureHex);
		Send(me, "bang", 0);
		CHECK(1 <= me->mainHex && me->mainHex <= 64, "bang: hexagram %d", me->mainHex);
		}
	// 3. All hexagrams: without a future no line changes, with one exactly those that differ
	for (i = 1; i <= 64; i += 1) {
		me = (objIChing*) IChingNew(0, 0);
		Send(me, "int", i);
		CHECK(strlen(gLPSent) > 100, "hexagram %d: hardly any text", i);
		CHECK(Count(Send(me, "lines", 1), means) == 0, "hexagram %d without a future: %d changing lines", i, Count(gLPSent, means));
		for (k = 1; k <= 64; k += 1) {
			int want = __builtin_popcount(kHexagramInfo[i - 1].theLines ^ kHexagramInfo[k - 1].theLines);
			me->futureHex = k;
			Send(me, "lines", 1);
			CHECK(Count(gLPSent, means) == want, "%d to %d: %d lines, not %d", i, k, Count(gLPSent, means), want);
			}
		// 4. The options: 2 = governing (and constituting) lines, 3 = all; trigrams 2 = also the middle ones
		k = __builtin_popcount(kHexagramInfo[i - 1].gov) + __builtin_popcount(kHexagramInfo[i - 1].con);
		Send(me, "lines", 2);
		CHECK(me->lineOpts == lOptsGov && Count(gLPSent, means) == k, "lines 2, hexagram %d: %d, not %d", i, Count(gLPSent, means), k);
		CHECK(Count(Send(me, "lines", 3), means) == 6, "lines 3, hexagram %d: %d", i, Count(gLPSent, means));
		CHECK(Count(Send(me, "trigrams", 1), "\n") == 3, "trigrams 1: %s", gLPSent);
		CHECK(Count(Send(me, "trigrams", 2), "\n") == 5, "trigrams 2: %s", gLPSent);
		}
	return lptest_result();
	}
