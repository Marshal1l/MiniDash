import json, os, glob

data = json.load(open('analysis/type_to_sprite.json'))
bg_map = json.load(open('analysis/bg_map.json'))
worlds = {fn: {int(k): v for k, v in m.items()} for fn, m in data['worlds'].items()}
merged = {int(k): v for k, v in data['merged'].items()}

# Build set of all available image names (.cfg + .png + .jpg)
all_imgs = set()
import struct
for p in glob.glob('extracted/assets/game/images/*.cfg'):
    b = open(p, 'rb').read()
    _, npg = struct.unpack_from('<2i', b, 0)
    off = 8
    for _ in range(npg):
        ni, = struct.unpack_from('<i', b, off); off += 4
        for _ in range(ni):
            sl, = struct.unpack_from('<i', b, off); off += 4
            nm = b[off:off+sl].rstrip(b'\x00').decode('ascii', 'replace')
            off += sl + 32
            all_imgs.add(nm)
for p in glob.glob('extracted/assets/game/images/*.png'):
    all_imgs.add(os.path.splitext(os.path.basename(p))[0])
all_jpgs = set(os.path.splitext(os.path.basename(p))[0] for p in glob.glob('extracted/assets/game/images/*.jpg'))

def res_sp(nm):
    if nm in all_imgs: return nm
    if ('2x_' + nm) in all_imgs: return '2x_' + nm
    return nm

def res_jpg(nm):
    if nm in all_jpgs: return nm + '.jpg'
    if ('2x_' + nm) in all_jpgs: return '2x_' + nm + '.jpg'
    return 'background_w2_960x640_03.jpg'

# Recovered extra sprites per world from Load* +4/loop slots
extra_common = {
    1: res_sp('100x40a'),
    57: res_sp('2x_mushroom'),
    58: res_sp('door_01'),
    99: res_sp('2x_mushroom'),
    204: res_sp('bird_1_stay_01'),
    220: '',  # fx_dust particle spawner (invisible)
}
extra_by_world = {
    '_Z10LoadWorld1v': {
        0: res_sp('w2_100x100a'),
        116: res_sp('w2_elevator_140x20a_03'),
        183: res_sp('w2_gun_60x60a'),
        340: res_sp('w2_mechanics_90x70a'),
        400: res_sp('bonus1_60x30'),
        409: res_sp('bonus3_150x150_black'),
        472: res_sp('2x_sand_40x40_01'),
        476: res_sp('2x_water_40x40_0001'),
        477: res_sp('2x_water_40x40_0001'),
        478: res_sp('w2_200x40'),
        505: res_sp('w2_val_40x40a'),
        598: res_sp('w2_graffiti_11'),
    },
    '_Z10LoadWorld2v': {
        0: res_sp('100x100a'),
        47: res_sp('shesterenka_40x40_01'),
        80: res_sp('2x_cycle_100x100_04'),
        95: res_sp('mechanism_30x30a'),
        96: res_sp('mechanism_30x30b'),
        97: res_sp('mechanism_30x30c'),
        206: res_sp('rocket_gun'),
        215: res_sp('bones_40x40_1'),
        216: res_sp('bones_40x40_2'),
        223: res_sp('shesterenka_60x60'),
        224: res_sp('shesterenka_80x80'),
    },
    '_Z10LoadWorld3v': {
        602: res_sp('w3_fanblock_01'),
        651: res_sp('w3_laser_gun'),
        739: res_sp('w3_goodturret'),
        743: res_sp('w3_tube_20x20'),
    },
    '_Z15LoadBonusWorldsv': {
        116: res_sp('w2_elevator_140x20a_03'),
        400: res_sp('bonus1_60x30'),
        409: res_sp('bonus3_150x150_black'),
        421: res_sp('bonus4_block_30x30a'),
        441: res_sp('bonus2_gun_pas'),
        467: res_sp('bonus5_monster_50x40_01'),
        494: res_sp('bonus7_rocket_pod'),
    },
    '_Z17LoadWorldTutorialv': {
        598: res_sp('w2_graffiti_11'),
    },
    '_Z17LoadWorld_Level_0v': {
        116: res_sp('w2_elevator_140x20a_03'),
        340: res_sp('w2_mechanics_90x70a'),
        505: res_sp('w2_val_40x40a'),
    },
}

def classify(tid, sp):
    if tid == 220 or not sp:
        return 'RectKind::Decor'
    s = sp.lower()
    if 'lavastolb_pas' in s or 'lavastolb_connector' in s:
        return 'RectKind::Decor'
    if any(k in s for k in ['spike', 'lava', 'chainsaw', 'fire', 'acid', 'laser', 'electr', 'thorn', 'saw', 'sekira', 'deathball', 'monster']):
        return 'RectKind::Hazard'
    if 'circular_' in s and 'circular_block' not in s:
        return 'RectKind::Hazard'
    if any(k in s for k in ['porshen', 'spring', 'batut', 'bounce']):
        return 'RectKind::BouncePad'
    if any(k in s for k in ['portal', 'teleport']):
        return 'RectKind::Portal'
    if 'circular_block' in s or 'elevator' in s or 'platform' in s or 'lift' in s:
        return 'RectKind::MovingPlatform'
    if 'fallenblock' in s or 'fallblock' in s:
        return 'RectKind::CrumbleBlock'
    if 'door_01' in s or 'fxend_level_pod' in s:
        return 'RectKind::ExitDoor'
    if any(k in s for k in ['mushroom', 'secret_item', 'star_']):
        return 'RectKind::Collectible'
    if any(k in s for k in ['banner', 'baner', 'grass', 'tree', 'palm', 'bush', 'cloud', 'arrow', 'graffiti', 'fon', 'lamp', 'sign', 'provoda', 'chain_', 'window', 'decor', 'bones', 'bird_', 'barrel', 'mechanics_', 'mechanism_', 'tileset2_', 'shesterenka', 'water']):
        return 'RectKind::Decor'
    return 'RectKind::Solid'

world_order = [
    ('WORLD_LEVEL0', '_Z17LoadWorld_Level_0v'),
    ('WORLD_1', '_Z10LoadWorld1v'),
    ('WORLD_2', '_Z10LoadWorld2v'),
    ('WORLD_3', '_Z10LoadWorld3v'),
    ('WORLD_TUTORIAL', '_Z17LoadWorldTutorialv'),
    ('WORLD_BONUS', '_Z15LoadBonusWorldsv'),
]

lines = [
    '#pragma once',
    '#include "game/GameRect.h"',
    '#include <unordered_map>',
    '',
    'enum WorldId {',
    '    WORLD_LEVEL0 = 0,',
    '    WORLD_1 = 1,',
    '    WORLD_2 = 2,',
    '    WORLD_3 = 3,',
    '    WORLD_TUTORIAL = 4,',
    '    WORLD_BONUS = 5,',
    '};',
    '',
    'struct TypeInfo {',
    '    const char* sprite;',
    '    RectKind kind;',
    '    bool animated;',
    '};',
    '',
    'inline WorldId GetWorldIdForLevel(int levelIndex) {',
    '    if (levelIndex == 0) return WORLD_LEVEL0;',
    '    if (levelIndex == 19 || (levelIndex >= 41 && levelIndex <= 47)) return WORLD_TUTORIAL;',
    '    if ((levelIndex >= 1 && levelIndex <= 50) || levelIndex == 92) return WORLD_1;',
    '    if (levelIndex >= 51 && levelIndex <= 99) return WORLD_2;',
    '    if (levelIndex >= 101 && levelIndex <= 150) return WORLD_3;',
    '    return WORLD_BONUS;',
    '}',
    '',
    'inline const char* GetBackgroundFilename(int bgId) {',
    '    switch (bgId) {'
]

for k in sorted(int(x) for x in bg_map.keys()):
    fn = res_jpg(bg_map[str(k)])
    lines.append(f'    case {k}: return "images/{fn}";')

lines += [
    '    default: return "images/background_w2_960x640_03.jpg";',
    '    }',
    '}',
    ''
]

# Exact looping animated typeIds verified from lib_mini_dash_ndk.so (sprites[tid][k>0])
animated_common = {58, 204}
animated_by_world = {
    '_Z10LoadWorld1v': {21, 22, 111, 118, 173, 177, 178, 195, 197, 328, 329, 500, 501, 503, 504, 506},
    '_Z10LoadWorld2v': {16, 21, 22, 26, 27, 28, 29, 30, 47, 70, 71, 72, 73, 74, 205, 260, 262, 264},
    '_Z10LoadWorld3v': {602, 606, 652, 653, 654, 736},
    '_Z15LoadBonusWorldsv': {413, 414, 459, 464, 467, 491},
    '_Z17LoadWorldTutorialv': set(),
    '_Z17LoadWorld_Level_0v': {111, 177, 178, 197, 504},
}
all_animated = set(animated_common)
for _s in animated_by_world.values():
    all_animated |= _s

for w_enum, fn in world_order:
    wmap = dict(extra_common)
    wmap.update(worlds.get('_Z19LoadCommonWorldDatav', {}))
    wmap.update(worlds.get(fn, {}))
    wmap.update(extra_by_world.get(fn, {}))
    wanim = animated_common | animated_by_world.get(fn, set())
    lines.append(f'inline const std::unordered_map<int, TypeInfo>& GetMap_{w_enum}() {{')
    lines.append('    static const std::unordered_map<int, TypeInfo> kMap = {')
    for tid in sorted(wmap):
        sp = wmap[tid]
        kd = classify(tid, sp)
        an = 'true' if tid in wanim else 'false'
        lines.append(f'        {{{tid}, {{"{sp}", {kd}, {an}}}}},')
    lines.append('    };')
    lines.append('    return kMap;')
    lines.append('}')
    lines.append('')

lines.append('inline const std::unordered_map<int, TypeInfo>& GetMergedTypeMap() {')
lines.append('    static const std::unordered_map<int, TypeInfo> kMap = {')
m_all = dict(merged)
m_all.update(extra_common)
for _, em in extra_by_world.items():
    for tid, sp in em.items():
        m_all.setdefault(tid, sp)
for tid in sorted(m_all):
    sp = m_all[tid]
    kd = classify(tid, sp)
    an = 'true' if tid in all_animated else 'false'
    lines.append(f'        {{{tid}, {{"{sp}", {kd}, {an}}}}},')
lines.append('    };')
lines.append('    return kMap;')
lines.append('}')
lines.append('')
lines.append('inline const TypeInfo* LookupTypeInfo(WorldId worldId, int typeId) {')
lines.append('    const std::unordered_map<int, TypeInfo>* tbl = nullptr;')
lines.append('    switch (worldId) {')
for w_enum, _ in world_order:
    lines.append(f'    case {w_enum}: tbl = &GetMap_{w_enum}(); break;')
lines.append('    default: tbl = &GetMergedTypeMap(); break;')
lines.append('    }')
lines.append('    auto it = tbl->find(typeId);')
lines.append('    if (it != tbl->end()) return &it->second;')
lines.append('    const auto& fb = GetMergedTypeMap();')
lines.append('    auto it2 = fb.find(typeId);')
lines.append('    return (it2 != fb.end()) ? &it2->second : nullptr;')
lines.append('}')

with open('win_client/src/engine/TypeMap.h', 'w', encoding='utf-8') as f:
    f.write('\n'.join(lines))

print('Generated complete TypeMap.h with', len(m_all), 'types and', len(bg_map), 'backgrounds!')
