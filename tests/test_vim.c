// object: lp.vim
/*
 *	lp.vim (2026-11-29, user's request: check usim, uuim, isim, iuim, lcm, wcm): every
 *	mutation type as creation argument and as message, the values against the published
 *	formulas, the share of mutants in the irregular types, and integer arguments.
 */
#include "lptest.h"
#include "Mutators/flim.c"
#include "objrun.h"

extern double gLPLastFloat;

static tMutator* Make(const char* args)
	{
	t_atom	a[8];
	int		n = 0;
	char	buf[128], *tok;
	strncpy(buf, args, sizeof buf - 1); buf[sizeof buf - 1] = 0;
	for (tok = strtok(buf, " "); tok && n < 8; tok = strtok(NULL, " ")) {
		char* end;
		long l = strtol(tok, &end, 10);
		if (*end == 0) atom_setlong(a + n++, l);
		else {
			double d = strtod(tok, &end);
			if (*end == 0) atom_setfloat(a + n++, d);
			else atom_setsym(a + n++, gensym(tok));
			}
		}
	return (tMutator*) NewMutator(gensym("lp.vim"), n, a);
	}

static double Mutate(tMutator* me, double s, double t)
	{ FlimTarget(me, t); FlimSource(me, s); return gLPLastFloat; }

	// Share of outputs equal to the target-based mutant (source 3, target -5) in n steps
static double MutantShare(tMutator* me, int n, double mutant)
	{
	int i, k = 0;
	for (i = 0; i < n; i += 1) if (Mutate(me, 3.0, -5.0) == mutant) k += 1;
	return (double) k / n;
	}

int main(void)
	{
	static const char* names[] = { "usim", "isim", "uuim", "iuim", "wcm", "lcm" };
	// source 3, target -5, omega 0.5 (uniform types) / 1 (irregular types)
	static const double half[]  = { -1.0, 0, 4.0, 0, 0.0, 0 },
						full[]  = { -5.0, -5.0, 5.0, 5.0, -3.0, -3.0 };
	int i;
	ext_main(NULL);
	{
	// rel with a delta emphasis, sent as Max does (a double): was 0 until 2026-12-16
	static const double deltas[] = { 0.5, -0.25, 0.3, 1.0, 0.0 };
	tMutator* me = Make("usim 0.5");
	for (i = 0; i < 5; i += 1) {
		lpSendNumber(me, "rel", deltas[i]);
		CHECK(fabs(me->params.delta - deltas[i]) < 1e-6, "rel %g: delta emphasis %g", deltas[i], me->params.delta);
		}
	}

	for (i = 0; i < 6; i += 1) {
		char args[64];
		tMutator* me;
		// type as argument, omega 1.0
		snprintf(args, sizeof args, "%s 1.0", names[i]);
		me = Make(args);
		CHECK(CalcMutationIndex(me) == i, "%s: argument sets type %d", names[i], CalcMutationIndex(me));
		CHECK(Mutate(me, 3, -5) == full[i], "%s omega 1: %g, expected %g", names[i], gLPLastFloat, full[i]);
		// omega 0: identity
		DoOmega(me, 0.0);
		CHECK(Mutate(me, 3, -5) == 3.0, "%s omega 0: %g, expected 3", names[i], gLPLastFloat);
		// type as message
		me = Make("0.5");
		((void (*)(tMutator*)) lpMethod(names[i]))(me);
		CHECK(CalcMutationIndex(me) == i, "%s: message sets type %d", names[i], CalcMutationIndex(me));
		if (i % 2 == 0)
			CHECK(fabs(Mutate(me, 3, -5) - half[i]) < 1e-12, "%s omega 0.5: %g, expected %g",
				  names[i], gLPLastFloat, half[i]);
		else {
			double share = MutantShare(me, 100000, full[i]);
			CHECK(fabs(share - 0.5) < 0.01, "%s omega 0.5: %.3f mutants, expected 0.5", names[i], share);
			}
		// negative source for the unsigned and contour types
		DoOmega(me, 1.0);
		}
	{	// uuim keeps the source's sign (2026 fix), wcm moves between the signs
		tMutator* me = Make("uuim 0.5");
		CHECK(Mutate(me, -3, 5) == -4.0, "uuim -3 -> 5 at 0.5: %g, expected -4", gLPLastFloat);
		me = Make("wcm 0.25");
		CHECK(Mutate(me, -4, 1) == -2.0, "wcm -4 -> +1 at 0.25: %g, expected -2", gLPLastFloat);
		}
	{	// irregular types at omega 0 and 0.1: share of mutants
		static const char* irr[] = { "isim", "iuim", "lcm" };
		static const double om[] = { 0.0, 0.1, 0.9 };
		int j, k;
		for (j = 0; j < 3; j += 1) for (k = 0; k < 3; k += 1) {
			char args[64];
			tMutator* me;
			double share;
			snprintf(args, sizeof args, "%s %g", irr[j], om[k] == 0 ? 0.000 : om[k]);
			me = Make(irr[j]);
			DoOmega(me, om[k]);
			share = MutantShare(me, 100000, j == 0 ? -5.0 : (j == 1 ? 5.0 : -3.0));
			CHECK(fabs(share - om[k]) < 0.01, "%s omega %g: %.3f mutants", irr[j], om[k], share);
			}
		}
	{	// integer arguments (Max types "1" as an int): omega 1
		tMutator* me = Make("isim 1");
		CHECK(me->params.omega == 1.0, "lp.vim isim 1: omega %g, expected 1", me->params.omega);
		me = Make("usim 0.5 0.0 -1.5");
		CHECK(me->params.delta == -1.0, "delta argument -1.5: %g, expected -1", me->params.delta);
		}
	return lptest_result();
	}
