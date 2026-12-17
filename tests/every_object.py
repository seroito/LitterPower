#!/usr/bin/env python3
"""Create, run and delete every lp.* object, with memory, undefined behaviour and leak checks (Linux or macOS, no Max).

    tests/every_object.py                  all lp.* objects (not the Jitter lbj.* ones)
    tests/every_object.py lp.i lp.feta~    only these
    tests/every_object.py --self-test      planted faults must be found

Each object is created three times with Max's default arguments. It gets bangs, or signal vectors of 64, 16 and 1
samples in buffers of exactly that length (so one sample too many is seen), and is deleted by its free method.
Nothing may stay allocated. From JamomaCore's ctest "every" (2026-12-16): the other tests never delete an object.
Found here 2026-12-17: lp.feta~ wrote past the end of vectors below 32 samples.
Not covered: memory taken only by certain messages or arguments. Exit status 1 for any finding.
"""
import os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_tests                                                # noqa: E402

TEMPLATE = r'''// object: %(name)s
#include "lptest.h"
#include "%(src)s"
#include "objrun.h"

static char* volatile gPlant[3];			// for --self-test

static void Vectors(void* me, long vec)
	{
	double*	in[kLPIO];
	double*	out[kLPIO];
	short	count[2 * kLPIO];
	long	k, j, n;
	for (k = 0; k < 2 * kLPIO; k += 1) count[k] = 1;
	for (k = 0; k < kLPIO; k += 1) {
		in[k] = (double*) malloc(vec * sizeof(double));
		out[k] = (double*) malloc(vec * sizeof(double));
		}
	gLPPerform = NULL;
	((void (*)(void*, void*, short*, double, long, long)) lpMethod("dsp64"))(me, NULL, count, 44100.0, vec, 0);
	if (gLPPerform) for (n = 0; n < 20; n += 1) {
		for (k = 0; k < kLPIO; k += 1) for (j = 0; j < vec; j += 1) in[k][j] = out[k][j] = 0.25;
		((void (*)(void*, void*, double**, long, double**, long, long, long, void*)) gLPPerform)
			(me, NULL, in, kLPIO, out, kLPIO, vec, 0, NULL);
		}
	for (k = 0; k < kLPIO; k += 1) { free(in[k]); free(out[k]); }
	}

t_max_err object_free(void* x);

int main(void)
	{
	int i;
	alarm(120);
	ext_main(NULL);
	for (i = 0; i < 3; i += 1) {
		void* me = lpMake("%(name)s");
		if (me == NULL) { printf("no object\\n"); return 1; }
		if (lpMethod("dsp64")) { Vectors(me, 64); Vectors(me, 16); Vectors(me, 1); }
		else lpRun(me, 20, 0.5);
		%(plant)s
		object_free(me);
		}
	return 0;
	}
'''


def run(t, lib, work, plant=''):
    """'' or what went wrong with the object."""
    work = tempfile.mkdtemp(dir=work)
    test = os.path.join(work, 'test_every.c')
    with open(test, 'w') as f:
        f.write('#include <unistd.h>\n' + TEMPLATE % dict(name=t['name'], src=t['srcs'][0], plant=plant))
    exe, err = run_tests.build(test, t, lib, work)
    if exe is None:
        return 'build: ' + err.strip()[-1500:]
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=%d' % (sys.platform != 'darwin'))
    r = subprocess.run([exe], capture_output=True, text=True, errors='replace', env=env)
    if r.returncode == 0:
        return ''
    out = r.stdout[-300:] + r.stderr
    short = re.findall(r'max stub called: \S+|[^\n]*runtime error: [^\n]*|ERROR: AddressSanitizer: [^\n]{0,80}|SUMMARY: [^\n]*|#[0-4] [^\n]*', out)
    return 'exit %d\n   ' % r.returncode + '\n   '.join(short[:14] or out.splitlines()[-8:])


def self_test(targets, lib, work):
    t = next(t for t in targets if t['name'] == 'lp.poppy~')
    cases = {'clean': ('', ''), 'leak': ('gPlant[i] = malloc(9); gPlant[i] = NULL;', 'leaked'),
             'past the end': ('{ char* volatile p = malloc(9); p[9] = 1; free(p); }', 'heap-buffer-overflow')}
    bad = 0
    for name, (code, want) in cases.items():
        got = run(t, lib, work, code)
        if bool(got) != bool(want) or want not in got:
            print('self-test FAILED: %s: %s' % (name, got or 'nothing found'))
            bad += 1
    print('self-test: %d of %d wrong' % (bad, len(cases)))
    return 1 if bad else 0


def main():
    opts, want = run_tests.options(__doc__, ['--self-test'])
    run_tests.sanitize()
    targets, lib = run_tests.check.targets()
    todo = [t for t in targets if t['name'].startswith('lp.') and (not want or t['name'] in want)]
    if len(todo) < max(1, len(want)):
        sys.exit('no such object: ' + ' '.join(set(want) - {t['name'] for t in todo}))
    bad = 0
    with tempfile.TemporaryDirectory() as work, ThreadPoolExecutor(os.cpu_count()) as ex:
        if opts:
            return self_test(targets, lib, work)
        for t, res in zip(todo, ex.map(lambda t: run(t, lib, work), todo)):
            if res:
                bad += 1
                print('FAIL  %s: %s' % (t['name'], res), flush=True)
    print('%d objects created, run and deleted, %d with findings' % (len(todo), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
