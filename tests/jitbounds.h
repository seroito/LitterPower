/*
 *	jitbounds.h: checks of the bounded white noise fill functions shared by the tests of
 *	lbj.tata and lbj.titi (char, long, float32, float64) with no, one and two limits.
 *
 *	Found 2026-12-15 (MSVC warning C4700): lbj.titi never set the float64 maximum and did not
 *	clamp limits; in both objects a single limit was ignored for long matrices (min alone also
 *	for float), and negative long minima were missed by rounding towards 0.
 */
#pragma once
#include "jitcheck.h"

typedef struct { double lo, hi; } tRange;

static void SetLimit(t_atom* a, int set, double v) {
	if (set) atom_setfloat(a, v); else atom_setsym(a, gensym("default"));
	}

// Fill all four buffers; every value must lie in [lo, hi] and come close to both ends
static void Bounds(const char* what, int hasMin, double min, int hasMax, double max,
					tRange rc, tRange rl, tRange rf) {
	tTaus88Data	t;
	tVecData	v;
	long		i, k;
	OPS;

	memset(dBuf, 0x7f, sizeof dBuf);			// visible rubbish if nothing is written
	SetLimit(&v.min, hasMin, min);
	SetLimit(&v.max, hasMax, max);
	Taus88Seed(&t, 12345);
	oc.stride = 1;	Taus88CharVector(&t, kN, &v, &oc);
	Taus88LongVector(&t, kN, &v, &ol);
	Taus88FloatVector(&t, kN, &v, &of);
	Taus88DoubleVector(&t, kN, &v, &od);

	for (k = 0; k < 4; k += 1) {
		static const char* names[] = { "char", "long", "float32", "float64" };
		tRange	r = k == 0 ? rc : k == 1 ? rl : rf;
		double	lo = 1e300, hi = -1e300, width = r.hi - r.lo, slack = width * 0.01;
		for (i = 0; i < kN; i += 1) {
			double x = k == 0 ? cBuf[i] : k == 1 ? lBuf[i] : k == 2 ? fBuf[i] : dBuf[i];
			if (x < lo) lo = x;
			if (x > hi) hi = x;
			}
		CHECK(lo >= r.lo && hi <= r.hi, "%s %s: %g..%g leaves %g..%g", what, names[k], lo, hi, r.lo, r.hi);
		CHECK(lo <= r.lo + slack && hi >= r.hi - slack, "%s %s: %g..%g does not fill %g..%g",
				what, names[k], lo, hi, r.lo, r.hi);
		}
	}

// Every value of a small long range is about equally frequent (also negative ones)
static void Even(long min, long max) {
	tTaus88Data	t;
	tVecData	v;
	long		i, n, count = max - min + 1;
	OPS; (void) oc; (void) of; (void) od;
	atom_setlong(&v.min, min);
	atom_setlong(&v.max, max);
	Taus88Seed(&t, 99);
	Taus88LongVector(&t, kN, &v, &ol);
	for (n = min; n <= max; n += 1) {
		long hits = 0;
		for (i = 0; i < kN; i += 1) hits += lBuf[i] == n;
		CHECK(hits > kN / count * 0.8 && hits < kN / count * 1.2, "%ld..%ld: value %ld came %ld of %d times",
				min, max, n, hits, kN);
		}
	}

// What was right before 2026-12-15 stays bit for bit the same
static void Unchanged(void) {
	tTaus88Data	t, u;
	tVecData	v;
	long		i, bad = 0;
	OPS; (void) oc;
	atom_setlong(&v.min, 10);	atom_setlong(&v.max, 20);
	Taus88Seed(&t, 7);	u = t;
	Taus88LongVector(&t, kN, &v, &ol);
	for (i = 0; i < kN; i += 1) bad += lBuf[i] != (t_int32) (10.0 + 11.0 * ULong2Unit_Zo(Taus88(&u)));
	SetLimit(&v.min, 0, 0);		SetLimit(&v.max, 0, 0);
	Taus88LongVector(&t, kN, &v, &ol);
	for (i = 0; i < kN; i += 1) bad += lBuf[i] != (t_int32) Taus88(&u);
	Taus88FloatVector(&t, kN, &v, &of);
	for (i = 0; i < kN; i += 1) bad += fBuf[i] != (float) ULong2Unit_ZO(Taus88(&u));
	atom_setfloat(&v.min, 0.25);	atom_setfloat(&v.max, 0.5);
	Taus88FloatVector(&t, kN, &v, &of);
	for (i = 0; i < kN; i += 1) bad += fBuf[i] != (float) (0.25 + 0.25 * ULong2Unit_ZO(Taus88(&u)));
	CHECK(bad == 0, "%ld values differ from the former ones", bad);
	}

// The whole matrix loop as Max calls it, on a new object (tJitCore and JitNew are defined by the test file):
// without limits minCount and maxCount were 0 and "i % minCount" divided by 0 (crash, SIGFPE)
t_symbol	*_jit_sym_char, *_jit_sym_long, *_jit_sym_float32, *_jit_sym_float64;
void* jit_object_alloc(void* c) { (void) c; return calloc(1, sizeof(tJitCore)); }
static void Crashed(int s) { (void) s; printf("CRASH (division by 0) at %s\n", gWhere); fflush(stdout); _exit(1); }

static void Matrix(const char* what, tJitCore* me, long planes, double lo, double hi) {
	enum { kW = 40, kH = 30 };
	static unsigned char	m[kW * kH * 4];
	t_jit_matrix_info		info;
	long					i, dim[2] = { kW, kH };
	int						a = 255, b = 0;
	memset(&info, 0, sizeof info);
	info.type = _jit_sym_char;
	info.planecount = planes;	info.dimcount = 2;
	info.dim[0] = kW;			info.dim[1] = kH;
	info.dimstride[0] = planes;	info.dimstride[1] = kW * planes;
	snprintf(gWhere, sizeof gWhere, "%s, %ld planes", what, planes);
	signal(SIGFPE, Crashed);
	memset(m, 77, sizeof m);
	RecurseDimensions(me, 2, dim, planes, &info, (char*) m);
	for (i = 0; i < kW * kH * planes; i += 1) { if (m[i] < a) a = m[i]; if (m[i] > b) b = m[i]; }
	CHECK(a >= lo && b <= hi && a <= lo + 5 && b >= hi - 5, "%s: %d..%d, not %g..%g", gWhere, a, b, lo, hi);
	}

static void NewObject(void) {
	long planes;
	_jit_sym_char = gensym("char");
	for (planes = 1; planes <= 4; planes += 1) {
		tJitCore* me = JitNew();
		Matrix("new object", me, planes, 0, 255);
		me->minCount = me->maxCount = 1;
		atom_setlong(&me->min[0], 100);		atom_setlong(&me->max[0], 150);
		Matrix("100 to 150", me, planes, 100, 150);
		me->minCount = me->maxCount = 0;	// the message "min" without a value
		Matrix("limits taken back", me, planes, 0, 255);
		free(me);
		}
	}

static int BoundsTest(void) {
	const double	kLo = -2147483648.0, kHi = 2147483647.0;
	#define R(a, b) ((tRange) { (a), (b) })
	Bounds("no limits",		0, 0, 0, 0,			R(0, 255),		R(kLo, kHi),		R(0, 1));
	Bounds("0.25 to 0.5",	1, 0.25, 1, 0.5,	R(0, 0),		R(0, 0),			R(0.25, 0.5));
	Bounds("min 0.5",		1, 0.5, 0, 0,		R(0, 255),		R(0, kHi),			R(0.5, 1));
	Bounds("max 0.5",		0, 0, 1, 0.5,		R(0, 0),		R(kLo, 0),			R(0, 0.5));
	Bounds("10 to 20",		1, 10, 1, 20,		R(10, 20),		R(10, 20),			R(1, 1));
	Bounds("20 to 10",		1, 20, 1, 10,		R(10, 20),		R(10, 20),			R(1, 1));
	Bounds("min 10",		1, 10, 0, 0,		R(10, 255),		R(10, kHi),			R(1, 1));
	Bounds("max 20",		0, 0, 1, 20,		R(0, 20),		R(kLo, 20),			R(0, 1));
	Bounds("-100 to 300",	1, -100, 1, 300,	R(0, 255),		R(-100, 300),		R(0, 1));
	Bounds("-3 to -1",		1, -3, 1, -1,		R(0, 0),		R(-3, -1),			R(0, 0));
	Bounds("-2e9 to 2e9",	1, -2e9, 1, 2e9,	R(0, 255),		R(-2e9, 2e9),		R(0, 1));
	Even(-2, 3);
	Even(-5, -1);
	Even(0, 5);
	Unchanged();
	NewObject();
	return lptest_result();
	}
