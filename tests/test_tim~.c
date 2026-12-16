// object: lp.tim~
/*
 *	lp.tim~ (2026-11-26, found by tests/fuzz.py): in relative mode with a mutation index far
 *	outside 0..1 the summed intervals grew to inf/NaN in the signal. Now samples beyond +-1e6
 *	become 0 and the relative chain restarts at the source; the output stays finite.
 *	2026-11-29: integer arguments (lp.tim~ isim 1) and irregular types with an omega signal
 *	below 0 (no mutation; was a negative mutant count converted to unsigned).
 */
#include "lptest.h"
#include "Mutators/tim~.c"
#include "objrun.h"

int main(void)
	{
	static const double vs[] = { -1e6, -1000, -10, -1, -0.5, 0, 0.3, 0.5, 1, 2, 10, 1000, 1e6 };
	unsigned i;
	ext_main(NULL);
	{
	// rel with a delta emphasis, sent as Max does (a double): was 0 until 2026-12-16
	tMutator* me = (tMutator*) lpMake("lp.tim~");
	lpSendNumber(me, "rel", 0.5);
	CHECK(me->params.delta == 0.5, "rel 0.5: delta emphasis %g", me->params.delta);
	}
	for (i = 0; i < sizeof vs / sizeof *vs; i += 1) {
		void* me = lpMake("lp.tim~");
		long bad;
		lpSendNumber(me, "rel", 0.0);			// relative intervals
		bad = lpRun(me, 3000, vs[i]);			// every input (source, target, omega, ...) at v
		CHECK(bad == 0, "relative mode, inputs %g: %ld samples not finite (%s)", vs[i], bad, gLPLastNonFinite);
		}
	{
		t_atom a[2];
		tMutator* me;
		static double src[64], tgt[64], out[64];
		int j, changed = 0;
		atom_setsym(a, gensym("isim"));
		atom_setlong(a + 1, 1);
		me = (tMutator*) NewMutator(gensym("lp.tim~"), 2, a);
		CHECK(me->params.omega == 1.0, "lp.tim~ isim 1: omega %g, expected 1", me->params.omega);
		for (j = 0; j < 64; j += 1) { src[j] = 0.3; tgt[j] = -0.5; }
		CalcAbsIrregCR(me, 64, src, tgt, out, -0.5f, 0.0f);
		for (j = 0; j < 64; j += 1) changed += (out[j] != 0.3);
		CHECK(changed == 0, "isim, omega signal -0.5: %d of 64 samples mutated", changed);
		CalcRelIrregCR(me, 64, src, tgt, out, -0.5f, 0.0f, 0.0f);
		for (j = 0; j < 64; j += 1) CHECK(isfinite(out[j]), "rel isim, omega -0.5: not finite");
		}
	return lptest_result();
	}
