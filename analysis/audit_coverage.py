import struct, glob, json, os, collections

data = json.load(open('analysis/type_to_sprite.json'))
worlds_raw = {fn: {int(k): v for k, v in m.items()} for fn, m in data['worlds'].items()}

def get_world_fn(lvl):
    if lvl == 0: return '_Z17LoadWorld_Level_0v'
    if lvl == 19 or (41 <= lvl <= 47): return '_Z17LoadWorldTutorialv'
    if (1 <= lvl <= 50) or lvl == 92: return '_Z10LoadWorld1v'
    if 51 <= lvl <= 99: return '_Z10LoadWorld2v'
    if 101 <= lvl <= 150: return '_Z10LoadWorld3v'
    return '_Z15LoadBonusWorldsv'

common = dict(worlds_raw.get('_Z19LoadCommonWorldDatav', {}))
common.update({57: '2x_fxend_mushroom', 58: 'door_01', 99: '2x_fxend_mushroom'})

missing_by_world = collections.defaultdict(collections.Counter)
total_rects = 0
matched_rects = 0
bg_ids = collections.Counter()

for p in sorted(glob.glob('extracted/assets/game/levels/level*.txt')):
    lvl = int(os.path.basename(p).replace('level','').replace('.txt',''))
    b = open(p, 'rb').read()
    n, = struct.unpack_from('<i', b, 0)
    if n == 0: continue
    bgId, = struct.unpack_from('<i', b[-540:], 36)
    bg_ids[bgId] += 1
    wfn = get_world_fn(lvl)
    wmap = dict(common)
    wmap.update(worlds_raw.get(wfn, {}))
    for i in range(n):
        tid, = struct.unpack_from('<i', b, 4 + i*284 + 4)
        total_rects += 1
        if tid in wmap:
            matched_rects += 1
        else:
            missing_by_world[wfn][tid] += 1

print(f'Total rects across all 204 levels: {total_rects}, matched: {matched_rects} ({100.0*matched_rects/total_rects:.1f}%)')
for wfn, cnts in missing_by_world.items():
    print(f'  {wfn}: {len(cnts)} missing typeIds, top 15: {cnts.most_common(15)}')
print('All bgIds used in levels:', sorted(bg_ids.keys()))
