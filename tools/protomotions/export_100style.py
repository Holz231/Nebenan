"""export_100style.py [--styles=A,B,...] [--jobs=n] dir model.xml out_dir: every motion of the 100STYLE dataset on the
model of export_mjcf.c, with export_motion.py. dir holds the dataset as its zip unpacks, the BVH files <Style>_<XX>.bvh
anywhere under it and Frame_Cuts.csv, which says for every style and every kind of motion from which frame to which
the motion is good: BR and BW run and walk backward, FR and FW forward, SR and SW sideways, ID stands, TR1 to TR3 turn.
Each becomes <Style>_<XX>.npz in out_dir, from its first good frame to its last, at 30 frames a second. A file that is
there already is not made again, so the script goes on where it stopped. With --styles only those styles, with --jobs
that many at a time, 1 without it. 15 seconds of motion take about 4 seconds on one core, all of the dataset some hours.
Reads the files only, runs nothing from them. Run with python3 -I, needs numpy."""
import csv
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from skip_frames import pieces  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
# the frames of the dataset per second, as its BVH files have them
FPS = 60.0


def find(root, name):
    for folder, _, files in os.walk(root):
        if name in files:
            return os.path.join(folder, name)
    return None


def one(job):
    source, model, out, start, stop = job
    command = [sys.executable, '-I', os.path.join(HERE, 'export_motion.py'), '--from=%.4f' % (start / FPS),
               '--to=%.4f' % (stop / FPS), source, model, out + '.part.npz']
    done = subprocess.run(command, capture_output=True, text=True)
    if done.returncode != 0:
        return '%s: failed, %s' % (os.path.basename(source), done.stderr.strip().split('\n')[-1][:120])
    os.replace(out + '.part.npz', out)
    return '%s: %s' % (os.path.basename(out), done.stdout.strip().split('\n')[0])


def main():
    options = {a.split('=')[0]: a.split('=', 1)[1] for a in sys.argv[1:] if a.startswith(('--styles=', '--jobs='))}
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 3:
        sys.exit('export_100style.py [--styles=A,B,...] [--jobs=n] dir model.xml out_dir')
    cuts = find(args[0], 'Frame_Cuts.csv')
    if cuts is None:
        sys.exit('no Frame_Cuts.csv under %s' % args[0])
    styles = options['--styles'].split(',') if '--styles' in options else None
    os.makedirs(args[2], exist_ok=True)
    jobs, missing, kept = [], 0, 0
    for row in csv.DictReader(open(cuts, encoding='utf-8', errors='replace')):
        style = row['STYLE_NAME'].strip()
        if styles is not None and style not in styles:
            continue
        for kind in sorted({key[:-6] for key in row if key.endswith('_START')}):
            start, stop = row[kind + '_START'].strip(), row[kind + '_STOP'].strip()
            if not start.isdigit() or not stop.isdigit():
                continue
            source = find(args[0], '%s_%s.bvh' % (style, kind))
            # without the frames where the recording is broken, see skip_frames.py: the pieces around them
            for letters, first, last in pieces(style, kind, int(start), int(stop)):
                out = os.path.join(args[2], '%s_%s%s.npz' % (style, kind, letters))
                if source is None:
                    missing += 1
                elif os.path.exists(out):
                    kept += 1
                else:
                    jobs.append((source, args[1], out, first, last))
    print('%d motions to make, %d there already, %d without their file' % (len(jobs), kept, missing))
    # a style asked for but not in the cuts, or a recording missing, would leave the data smaller without a word
    unknown = sorted(set(styles or []) - {r['STYLE_NAME'].strip() for r in csv.DictReader(open(cuts, encoding='utf-8', errors='replace'))})
    if unknown or missing:
        sys.exit('styles not in Frame_Cuts.csv: %s; motions without their file: %d' % (', '.join(unknown) or 'none', missing))
    failed = 0
    with ThreadPoolExecutor(max_workers=int(options.get('--jobs', 1))) as pool:
        for line in pool.map(one, jobs):
            print(line, flush=True)
            failed += ': failed, ' in line
    if failed:
        sys.exit('%d of %d motions failed' % (failed, len(jobs)))


if __name__ == '__main__':
    main()
