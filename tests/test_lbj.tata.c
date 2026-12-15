// object: lbj.tata
/*
 *	lbj.tata: limits min and max in every matrix type; see jitbounds.h.
 */
#include "lptest.h"
#include "Jitter/lbj.tata.c"
#define tJitCore	jcobTata
#define JitNew		TataJitNew
#include "jitbounds.h"

int main(void)
	{ return BoundsTest(); }
