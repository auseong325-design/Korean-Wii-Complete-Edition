"""Measure a PC patch bundle and its source SD package, using verified local files only."""
import argparse
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from kwce import patcher_wizard as wizard
from kwce import public_patch as pp


def content_totals(titles, system_shared):
    private = gross = 0
    shared = {}
    for records in titles:
        for rec in records:
            gross += rec['size']
            if rec['type'] == 0x8001:
                shared[rec['sha1']] = rec['size']
            else:
                private += rec['size']
    unique = private + sum(shared.values())
    additional = unique - sum(size for digest, size in shared.items() if digest in system_shared)
    return dict(gross=gross, unique=unique, additional=additional, shared_count=len(shared))


def review(bundle, observed):
    m = wizard.manifest(bundle)
    if pp.sha256((bundle / 'manifest.json').read_bytes()) != (bundle / 'manifest.sha256').read_text().strip():
        raise ValueError('manifest hash mismatch')
    sd = ROOT / 'workspace/hardware' / m['source_package']
    for path, rec in m['files'].items():
        if not wizard.file_ok(sd / path, rec):
            raise ValueError(f'package differs: {path}')
    sysmenu = None
    cache_sizes = {}
    for name, spec in m['bases'].items():
        path = bundle.parent / 'cache' / (hashlib.sha1(name.encode()).hexdigest()[:16] + '.wad')
        raw = path.read_bytes()
        if pp.sha256(raw) != spec['wad_sha256']:
            raise ValueError(f'base differs: {name}')
        cache_sizes[spec['wad_sha256']] = len(raw)
        if name == m['sysmenu']:
            sysmenu = pp.Wad(raw)
    system_shared = {r['sha1'] for r in sysmenu.records if r['type'] == 0x8001}
    datasets = {'original': [], 'patched': []}
    observations = {r['id']: r for r in observed['channels']}
    channels = []
    observed_data = 0
    for line in wizard.packages_lines(m):
        if line.startswith('#'):
            continue
        fields = line.split('|')
        if len(fields) >= 6 and fields[5] == '1':
            continue
        cid = fields[0]
        sizes = {}
        for key, filename in [('original', 'original.wad'), ('patched', 'korean.wad')]:
            wad = pp.Wad((sd / 'kwce-rc' / cid / filename).read_bytes())
            datasets[key].append(wad.records)
            sizes[key] = sum(r['size'] for r in wad.records)
        obs = observations[cid]
        observed_data += obs['data_bytes']
        if obs['content_bytes'] != sizes['patched']:
            raise ValueError(f'usage measurement belongs to another build: {cid}')
        channels.append(dict(name=wizard.CHANNELS[cid], **sizes, blocks=obs['content_blocks'] + obs['data_blocks']))
    totals = {}
    for key, records in datasets.items():
        totals[key] = content_totals(records, system_shared)
    modes = {mode: dict(bytes=wizard.Plan(m, mode).size, folder=folder) for mode, folder in wizard.OUT_NAMES.items()}
    return dict(package=m['source_package'], channels=channels, modes=modes,
                blocks=sum(c['blocks'] for c in channels), additional_content=totals['patched']['additional'],
                observed_data=observed_data,
                totals=totals, cache_sizes=cache_sizes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bundle', type=Path, default=ROOT / 'workspace/public/kwce-public-v7')
    parser.add_argument('--observed', type=Path, default=ROOT / 'configs/nand-usage-v1.json')
    parser.add_argument('--check', type=Path, help='compare against a desktop configuration snapshot')
    args = parser.parse_args()
    report = review(args.bundle, json.loads(args.observed.read_bytes()))
    if args.check:
        if report != json.loads(args.check.read_bytes()):
            raise SystemExit('storage snapshot differs')
        print('PASS storage snapshot')
    else:
        print(json.dumps(report, ensure_ascii=False, indent=2))


if __name__ == '__main__':
    main()
