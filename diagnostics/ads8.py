"""E8 ADS audit. Full E75/E8 logs only. Offline projections are not screen receipts."""
import argparse
import collections
import csv
import json
import math
import pathlib
import re
import statistics
import subprocess

Path = pathlib.Path
NAN = math.nan
TAG = re.compile(r'\b(E71Camera|E71Gate|E73Points|E71Probe|E73Frame|E75Gun|E8Shoulder|E72Studio) frame=\d+')
FIELDS = re.compile(r'(\w+)=([^\s]+)')


def vec(row, key):
    return tuple(float(x) for x in row.get(key, 'nan,nan,nan').split(','))


def read_csvs(log):
    # Never invent a player tick for a missing frame or a different session.
    snapshots = {}
    keys = 'pluginVersion ms camera guard gunState weaponForm x y z dir sprint slideState'.split()
    for suffix in ('.csv', '.transitions.csv'):
        path = log.with_suffix(suffix)
        if not path.exists():
            continue
        with path.open(encoding='utf-8-sig', newline='') as stream:
            for row in csv.DictReader(stream):
                if row.get('session') != log.stem.removeprefix('WOF-') or not (row.get('frame') or '').isdecimal():
                    continue
                snapshots[int(row['frame'])] = {k: row.get(k) or '' for k in keys}
    return snapshots


def read_receipts(log):
    updates = collections.defaultdict(dict)
    gate = collections.Counter()
    with log.open(encoding='utf-8-sig', errors='replace') as stream:
        for line in stream:
            match = TAG.search(line)
            if not match:
                continue
            rec = dict(FIELDS.findall(line[match.start():]))
            if match[1] == 'E71Gate':
                gate[rec.get('state')] += 1
            elif (rec.get('update') or '').isdecimal():
                updates[int(rec['frame']), int(rec['update'])][match[1]] = rec
    return updates, gate


def project_frame(k, reports, snap):
    c = reports['E71Camera']
    f = reports['E73Frame']
    p = reports['E71Probe']
    h = reports.get('E73Points', {})
    d = reports.get('E8Shoulder', {})
    fw = vec(p, 'forward')
    yaw = math.atan2(fw[0], fw[1])
    heading = math.degrees(math.remainder(yaw-float(c['yaw']), math.tau))
    def lateral(v):
        try:
            return ((vec(c, v)[0]-float(snap['x']))*math.cos(yaw)
                    -(vec(c, v)[1]-float(snap['y']))*math.sin(yaw))
        except (KeyError, ValueError):
            return NAN
    base, applied = vec(c, 'base')[0], vec(c, 'applied')[0]
    proposed = vec(c, 'command')[0]
    side = int(reports.get('E72Studio', {}).get('shoulder', 0))
    head, shoulder, gun = (vec(h, name) for name in ('head', 'shoulder', 'gunNode'))
    return dict(frame=k[0], update=k[1], generation=int(c['generation']), wall=float(c['time']),
                form=snap.get('weaponForm'), gun=snap.get('gunState'), guard=snap.get('guard'),
                direction=snap.get('dir'), sprint=snap.get('sprint'), slide=int(c['slide']),
                aim=int(f['aim']), release=int(f['returning']), alpha=float(f['alpha']),
                arm=float(f['arm']), nativeArm=float(f['native']), fov=float(f['fov']),
                collision=float(c['collision']), reason=c['reason'], external=int(c['external']),
                accepted=int(c['accepted']), separated=int(c['separated']), lateral=side,
                matched=int(c['worldMatched']), base=base, command=proposed, applied=applied,
                zero=int(abs(applied)<.00001 and abs(proposed)>2),
                preX=lateral('pre'), eyeX=lateral('world'), yawDiffDeg=heading,
                pivotEst=lateral('pre')-base-applied, pairedAtEntry=int(p['nextValid']),
                prevFrame=int(p['nextFrame']), prevUpdate=int(p['nextUpdate']),
                headU=head[0], headV=head[1], headDepth=head[2],
                shoulderU=shoulder[0], shoulderV=shoulder[1], gunU=gun[0],
                nearCenter=int(abs(head[0]-.50)<=.02) if math.isfinite(head[0]) else None,
                lens=int(f['certified']), reticle='Unknown', firing=int('E75Gun' in reports),
                preGap=d.get('preGap'), fade=d.get('fade'), pivotMeasured=d.get('pivotX'),
                legacyMeasured=d.get('legacyX'), preserved=d.get('paired'), candidateX=None)


def replay(exe, rows):
    """One-step replay of the lateral floor only, without predicting the next sweep.
    E75 did not journal pre-gap or axes. Restrict to 0-fade, no shot and a
    consecutive, same-shoulder plausible prior witness. Use root yaw as proxy.
    """
    data, subset = [], []
    for a, b in zip(rows, rows[1:]):
        if not (b['aim'] and b['zero'] and b['accepted'] and b['matched'] and not b['firing']
                and not b['preGap'] and b['pairedAtEntry'] and b['prevFrame'] == a['frame']
                and b['prevUpdate'] == a['update'] and a['update']+1 == b['update']
                and a['frame']+1 == b['frame'] and 0 < b['wall']-a['wall'] < .1
                and b['form'] and a['form']==b['form'] and a['generation']==b['generation']
                and a['lateral']==b['lateral'] and b['lateral'] in (1, 2)
                and not a['external'] and a['matched'] and abs(a['yawDiffDeg'])<.5
                and (a['collision']<=4 or a['separated'])
                and (a['collision']<=12 or a['aim'] or a['release'])):
            continue
        fields = (b['frame'], 1 if b['lateral']==1 else -1, a['pivotEst'], a['collision'],
                  a['arm'], b['base'], b['command'], 0., b['arm'])
        if all(map(math.isfinite, fields)):
            data.append(' '.join(map(str, fields))+'\n')
            subset.append(b)
    if not data:
        return
    out = subprocess.run([str(exe.resolve()), 'ads'], input=''.join(data),
                         capture_output=True, text=True, check=True)
    records = list(csv.DictReader(out.stdout.splitlines()))
    if len(records)!=len(subset):
        raise ValueError('Incomplete shoulder replay')
    for r, b in zip(records, subset):
        if int(r['frame']) != b['frame']:
            raise ValueError('Unpaired shoulder replay')
        b['candidateX'] = float(r['candidateX'])


def groups(rows):
    runs = []
    current = None
    previous = None
    for r in rows:
        if not r['aim']:
            current = None
        else:
            if (not current or previous['frame']+1!=r['frame'] or previous['generation']!=r['generation']
                    or not 0<r['wall']-previous['wall']<.1):
                current = []
                runs.append(current)
            current.append(r)
        previous = r
    return runs


def counts(rows):
    hx = [r['headU'] for r in rows if r['nearCenter'] is not None]
    hits = [abs(r['candidateX']) for r in rows if r['candidateX'] is not None]
    return dict(n=len(rows), zero=sum(r['zero'] for r in rows),
                zeroClear=sum(r['zero'] and r['collision']<=.25 for r in rows),
                heads=len(hx), near=sum(r['nearCenter'] or 0 for r in rows),
                headMedian=statistics.median(hx) if hx else None,
                projectionCertified=sum(r['lens'] for r in rows),
                matched=sum(r['matched'] for r in rows),
                separated=sum(r['separated'] for r in rows),
                candidates=len(hits), protected=sum(x>0 for x in hits),
                candidateMedian=statistics.median(hits) if hits else None)


def write(path, rows):
    if not rows:
        return
    with path.open('w', encoding='utf-8-sig', newline='') as f:
        out = csv.DictWriter(f, list(rows[0]))
        out.writeheader()
        out.writerows(rows)


def run(log, base, exe):
    updates, gate = read_receipts(log)
    csvs = read_csvs(log)
    rows = [project_frame(k, reports, csvs.get(k[0], {}))
            for k, reports in sorted(updates.items())
            if all(name in reports for name in ('E71Camera','E71Probe','E73Frame'))]
    if exe:
        replay(exe, rows)
    ads = [r for r in rows if r['aim']]
    runs = groups(rows)
    shots = [dict(start=g[0]['frame'], end=g[-1]['frame'], form=g[0]['form'],
                  initialAlpha=g[0]['alpha'], durationMs=(g[-1]['wall']-g[0]['wall'])*1000,
                  **counts(g)) for g in runs]
    events = []
    for i,s in sorted(csvs.items()):
        a = csvs.get(i-1)
        if a and a['camera']==s['camera']=='3P' and a['weaponForm']==s['weaponForm']:
            aiming = s['gunState'] in ('6','8')
            if (a['gunState'] in ('6','8')) != aiming:
                subset = [q for q in rows if i<=q['frame'] and
                          0<=q['wall']-float(s['ms'])*.001<.25 and q['aim']==aiming]
                events.append(dict(frame=i, edge='in' if aiming else 'out',
                                   form=s['weaponForm'], prior=a['gunState'], guard=s['guard'],
                                   **counts(subset)))
    forms = sorted(set(q['form'] for q in ads if q['form']))
    brief = dict(session=log.stem, versions=sorted({r['pluginVersion'] for r in csvs.values()}),
                 gates=gate, receipts=len(rows), observedRuns=len(runs),
                 edges=len(events), entries=sum(e['edge']=='in' for e in events),
                 entriesSampled=sum(e['edge']=='in' and e['heads']>0 for e in events),
                 entriesNear=sum(e['edge']=='in' and e['near']>0 for e in events),
                 entriesZero=sum(e['edge']=='in' and e['zero']>0 for e in events),
                 ads=counts(ads),
                 noSide=counts([r for r in ads if r['zero']]),
                 side=counts([r for r in ads if not r['zero']]),
                 byForm={f:counts([r for r in ads if r['form']==f]) for f in forms},
                 reasons=collections.Counter(q['reason'] for q in ads))
    out = base/log.stem
    out.mkdir(parents=True, exist_ok=True)
    write(out/'frames.csv',rows)
    write(out/'segments.csv',shots)
    write(out/'events.csv',events)
    (out/'summary.json').write_text(json.dumps(brief,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(brief))


if __name__=='__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('logs', nargs='+', type=Path)
    cli.add_argument('--replay', type=Path, help='WofCamera74 test executable')
    cli.add_argument('--out', type=Path, default=Path('audit/E8/ads'))
    args = cli.parse_args()
    for path in args.logs:
        run(path, args.out, args.replay)
