"""Inspect recorded qualification, references and the local Git LFS checkout without launching UE."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

region = Path(__file__).resolve().parents[1]
root = region.parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--cache', type=Path, help='Check the optional acquisition cache against source hashes')
args = parser.parse_args()


def require(ok, label):
    if not ok:
        raise SystemExit('Verification failed for ' + str(label))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


data = json.loads((region / 'Qualification.json').read_bytes())
tests = data['tests']
runs = {t['fullTestPath'] for t in tests}
require(len(tests) == 6 and len(runs) == 5, 'number of automation runs')
require(all(t['state'] == 'Success' and t['errors'] == 0 for t in tests), 'automation status')
campaign = [t for t in tests if t['fullTestPath'] == 'Odyssey.Planet.FirstHorizon']
require({t['rhi'] for t in campaign} == {'Metal', 'NullRHI'}, 'renderer coverage')
require(campaign[0]['checks'] == campaign[1]['checks'], 'campaign parity')
for check in ('campaign.first_horizon', 'partition.cells', 'persistence.reopened', 'explorer.reconnect'):
    require(check in campaign[0]['checks'], check)
count = sum(max(1, len(t['checks'])) for t in tests if t['rhi'] != 'Metal')
require(count == data['totals']['passed'] == data['totals']['distinct_checks'], 'unique check count')

require(len(data['evidence']) == 13, 'capture count')
for name, item in data['evidence'].items():
    photo = region / 'Evidence' / name
    require(digest(photo) == item['sha256'], name)
    with photo.open('rb') as stream:
        header = stream.read(24)
    require(header[:8] == b'\x89PNG\r\n\x1a\n' and struct.unpack('>II', header[16:24]) == (1280, 720), name)

content = root / 'Content' / 'Region01'
grid = json.loads((region / 'TerrainCheck.json').read_bytes())
require(grid['tile_seam_max_error_m'] < 1e-5 and grid['tiles'] == 64, 'tile borders')
tiles = [content / 'Terrain' / f'SM_R01_{x}{y}.uasset' for x in range(8) for y in range(8)]
for path in tiles + [content / 'L_Horizon.umap'] + list((content / 'Environment').glob('*.uasset')):
    with path.open('rb') as stream:
        require(stream.read(4) == b'\xc1\x83\x2a\x9e', path)

sources = json.loads((region / 'Sources.json').read_bytes())
received = sum(s['bytes'] + s.get('duplicate_request_bytes', 0) for s in sources.values())
if args.cache:
    for file, entry in sources.items():
        require(digest(args.cache / file) == entry['sha256'], file)
print(f'{count} distinct recorded checks, {len(tiles)} terrain tiles, 13 captures, {received:,} external bytes')
