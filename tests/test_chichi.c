// object: lp.chichi
/*
 *	lp.chichi: the right inlet (in1, degrees of freedom) is called as Max calls it, from the
 *	registered type (maxcall.h). Until 2026 it was registered as A_FLOAT for a handler that
 *	takes an integer, so the value that arrived was garbage. The mean of the distribution is
 *	the number of degrees of freedom.
 */
#include "lptest.h"
#include "Continuous/chichi.c"
#include "maxcall.h"

extern double gLPLastFloat;

int main(void)
	{
	enum { N = 100000 };
	static const int dofs[] = { 1, 5, 40 };
	objChiSquare* me;
	double sum;
	int k, j;
	
	ext_main(NULL);
	me = (objChiSquare*) ChichiNew(1, 4711);
	for (k = 0; k < 3; k += 1) {
		lpSendNumber(me, "in1", dofs[k]);
		CHECK(me->dof == dofs[k], "in1 %d: %lu degrees of freedom", dofs[k], (unsigned long) me->dof);
		if (me->dof != dofs[k]) continue;
		for (sum = 0.0, j = 0; j < N; j += 1) { ChichiBang(me); sum += gLPLastFloat; }
		CHECK(fabs(sum / N - dofs[k]) < 0.03 * dofs[k], "in1 %d: mean %g", dofs[k], sum / N);
		}
	lpSendNumber(me, "in1", -1.0);
	CHECK(me->dof == 40, "in1 -1 changed the degrees of freedom to %lu", (unsigned long) me->dof);
	return lptest_result();
	}
