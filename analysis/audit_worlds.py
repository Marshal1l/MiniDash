import os, re, struct, sys, json
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'analysis'))
from disasm import ElfArmAnalyzer

a = ElfArmAnalyzer(os.path.join(ROOT, 'extracted', 'lib', 'armeabi', 'lib_mini_dash_ndk.so'))

# 1. Inspect GOT pointers used by CalculateWorldID (0x00088590) and GetNumberOfStarsInWorld (0x0003ee0e)
# In CalculateWorldID:
# 0x00088596: add r6, pc -> pc = 0x00088596 + 4 = 0x0008859a; val = 0x000a1e96 => GOT_r6 = 0x0012a430
# 0x0008859a: add r7, pc -> pc = 0x0008859e; val = 0x000a1f3a => GOT_r7 = 0x0012a4d8
# 0x000885a0: add r5, pc -> pc = 0x000885a4; val = 0x000a1f38 => GOT_r5 = 0x0012a4dc
for name, got_addr in [('r6 (curLevel?)', 0x00088596+4+0x000a1e96),
                       ('r7 (worldStarts?)', 0x0008859a+4+0x000a1f3a),
                       ('r5 (worldCounts?)', 0x000885a0+4+0x000a1f38)]:
    sym = a.relocs.get(got_addr)
    val = a.read_u32(got_addr)
    print(f'{name}: got=0x{got_addr:08x} reloc={sym} val=0x{val:08x}')

# Find symbols for start/count/world tables
for vaddr, size, stype, shndx, nm in a.sym_list:
    if any(k in nm.lower() for k in ['world', 'level', 'bonus', 'set']) and shndx != 0 and stype == 1:
        print(f'  DATA SYM: 0x{vaddr:08x} size={size:4d} {nm}')

# Read start/count arrays if found via relocs
starts_sym = a.relocs.get(0x0008859a+4+0x000a1f3a)
counts_sym = a.relocs.get(0x000885a0+4+0x000a1f38)
if starts_sym and starts_sym[1] in a.name_to_sym:
    s_addr, s_sz = a.name_to_sym[starts_sym[1]]
    print(f'\n=== {starts_sym[1]} @ 0x{s_addr:08x} (size={s_sz}) ===')
    for i in range(min(20, s_sz // 8)):
        c0 = a.read_u32(s_addr + i*8)
        c1 = a.read_u32(s_addr + i*8 + 4)
        print(f'  world[{i:2d}]: set0_start={c0}, set1_start={c1}')
if counts_sym and counts_sym[1] in a.name_to_sym:
    c_addr, c_sz = a.name_to_sym[counts_sym[1]]
    print(f'\n=== {counts_sym[1]} @ 0x{c_addr:08x} (size={c_sz}) ===')
    for i in range(min(20, c_sz // 4)):
        cnt = a.read_u32(c_addr + i*4)
        print(f'  world[{i:2d}]: count={cnt}')

# 2. Audit all sprites across all 204 levels
atlases = ['allcommon', 'common_blocks', 'industrial_world', 'doodle_world', 'clay_world',
           'tutorial_world', 'bonus_worlds', 'level0sprites', 'character_lowres']
atlas_sprites = set()
img_dir = os.path.join(ROOT, 'extracted', 'assets', 'game', 'images')
for an in atlases:
    p = os.path.join(img_dir, an + '.cfg')
    if not os.path.exists(p): continue
    b = open(p, 'rb').read()
    _, npg = struct.unpack_from('<2i', b, 0)
    off = 8
    for _ in range(npg):
        ni, = struct.unpack_from('<i', b, off); off += 4
        for _ in range(ni):
            sl, = struct.unpack_from('<i', b, off); off += 4
            nm = b[off:off+sl].rstrip(b'\x00').decode('ascii', 'replace')
            off += sl + 32
            atlas_sprites.add(nm)
standalone_pngs = set(os.path.splitext(f)[0] for f in os.listdir(img_dir) if f.endswith('.png'))
avail = atlas_sprites | standalone_pngs

tm = open(os.path.join(ROOT, 'win_client', 'src', 'engine', 'TypeMap.h')).read()
world_maps = {}
for m in re.finditer(r'GetMap_(WORLD_\w+)\(\) \{(.*?)\n\}', tm, re.S):
    wn = m.group(1)
    mp = {}
    for e in re.finditer(r'\{(\d+), \{"([^"]*)", RectKind::(\w+), (true|false)\}\}', m.group(2)):
        mp[int(e.group(1))] = (e.group(2), e.group(3), e.group(4))
    world_maps[wn] = mp
merged_m = re.search(r'GetMergedTypeMap\(\) \{(.*?)\n\}', tm, re.S)
merged = {}
for e in re.finditer(r'\{(\d+), \{"([^"]*)", RectKind::(\w+), (true|false)\}\}', merged_m.group(1)):
    merged[int(e.group(1))] = (e.group(2), e.group(3), e.group(4))

def get_world(lvl):
    if lvl == 0: return 'WORLD_LEVEL0'
    if lvl == 19 or (41 <= lvl <= 47): return 'WORLD_TUTORIAL'
    if (1 <= lvl <= 50) or lvl == 92: return 'WORLD_1'
    if 51 <= lvl <= 99: return 'WORLD_2'
    if 101 <= lvl <= 150: return 'WORLD_3'
    return 'WORLD_BONUS'

lvl_dir = os.path.join(ROOT, 'extracted', 'assets', 'game', 'levels')
missing_tid = {}
missing_img = {}
fallback_to_merged = {}
for n in range(210):
    p = os.path.join(lvl_dir, f'level{n}.txt')
    if not os.path.exists(p): continue
    d = open(p, 'rb').read()
    cnt, = struct.unpack_from('<i', d, 0)
    if cnt == 0: continue
    w = get_world(n)
    wm = world_maps[w]
    for i in range(cnt):
        tid, = struct.unpack_from('<i', d, 4 + i*284 + 4)
        if tid in wm:
            info = wm[tid]
        elif tid in merged:
            info = merged[tid]
            fallback_to_merged.setdefault((w, tid, info[0]), set()).add(n)
        else:
            missing_tid.setdefault((w, tid), set()).add(n)
            continue
        sp = info[0]
        if sp and sp not in avail:
            missing_img.setdefault((w, tid, sp), set()).add(n)

print('\n=== SPRITE AUDIT ACROSS ALL 204 LEVELS ===')
print('Missing tid mappings:', len(missing_tid))
for k, lvls in sorted(missing_tid.items()):
    print('  MISSING TID:', k, 'levels:', sorted(lvls)[:15])
print('Missing sprite images:', len(missing_img))
for k, lvls in sorted(missing_img.items()):
    print('  MISSING IMG:', k, 'levels:', sorted(lvls)[:15])
print('Fallback to merged map:', len(fallback_to_merged))
for k, lvls in sorted(fallback_to_merged.items()):
    print('  FALLBACK:', k, 'levels:', sorted(lvls)[:15])
