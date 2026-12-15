// object: lbj.titi
/*
 *	lbj.titi: limits min and max in every matrix type; see jitbounds.h.
 */
#include "lptest.h"
#include "Jitter/lbj.titi.c"
#define tJitCore	jcobTiti
#define JitNew		TitiJitNew
#include "jitbounds.h"

int main(void)
	{ return BoundsTest(); }
