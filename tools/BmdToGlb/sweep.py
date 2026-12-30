"""Convert every BMD below a Data folder to a glTF binary of the same relative path, for the loader's
round-trip check (glb_model_tests, "glb_model: every converted BMD", MU_GLB_SWEEP_DIR).

    python -I sweep.py path/to/src/bin/Data out/glb-sweep [--jobs 4] [--only Object1]

Writes <out>/Data/<relative path>.glb and <out>/convert.json: per BMD, "ok" or the converter's error.
"""
import argparse, json, os, sys, time
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bmd_to_glb


def convert_one(job):
    src, dst = job
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    try:
        # Conventions 1: the check compares the model's and bones' names byte for byte with the BMD's.
        bmd_to_glb.convert(src, dst, conventions=1)
        return src, 'ok'
    except Exception as e:  # a BMD the converter cannot read is a sweep result, not a stop
        return src, f'{type(e).__name__}: {e}'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('data')
    ap.add_argument('out')
    ap.add_argument('--jobs', type=int, default=4)
    ap.add_argument('--only', default='', help='a folder below Data, e.g. Object1')
    a = ap.parse_args()
    root = os.path.join(a.data, a.only) if a.only else a.data
    jobs = []
    for folder, _, files in os.walk(root):
        for name in files:
            if name.lower().endswith('.bmd'):
                src = os.path.join(folder, name)
                rel = os.path.relpath(src, a.data)
                jobs.append((src, os.path.join(a.out, 'Data', rel[:-4] + '.glb')))
    jobs.sort()
    start = time.time()
    with ProcessPoolExecutor(a.jobs) as pool:
        results = dict((os.path.relpath(s, a.data).replace('\\', '/'), r)
                       for s, r in pool.map(convert_one, jobs, chunksize=16))
    os.makedirs(a.out, exist_ok=True)
    with open(os.path.join(a.out, 'convert.json'), 'w', encoding='utf-8') as f:
        json.dump(results, f, indent=1, sort_keys=True)
    failed = [k for k, v in results.items() if v != 'ok']
    print(f'{len(results)} BMDs, {len(failed)} not converted, {time.time() - start:.0f} s')
    for k in failed[:20]:
        print(f'  {k}: {results[k]}')


if __name__ == '__main__':
    main()
