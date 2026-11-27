import sys, struct, json
sys.path.insert(0, 'analysis')
from disasm import ElfArmAnalyzer
a = ElfArmAnalyzer('extracted/lib/armeabi/lib_mini_dash_ndk.so')

tbl_addr = 0x00071274
bg_map = {}
for bg_id in range(51):
    off = a.read_u16(tbl_addr + bg_id * 2)
    if off >= 0x8000: off -= 0x10000
    case_pc = tbl_addr + off * 2
    found = None
    last_lit = {}
    for pc in range(case_pc, case_pc + 80, 2):
        hw = a.read_u16(pc)
        if hw is None: break
        if (hw >> 11) == 0b01001:
            rt = (hw >> 8) & 7
            last_lit[rt] = a.read_u32(((pc + 4) & ~3) + (hw & 0xff) * 4)
        elif (hw >> 8) == 0b01000100:
            rm = (hw >> 3) & 0xf
            rdn = ((hw >> 4) & 8) | (hw & 7)
            if rm == 15 and rdn in last_lit:
                s = a.read_cstr((pc + 4 + last_lit[rdn]) & 0xffffffff)
                if s and len(s) > 3 and ('back' in s.lower() or 'bg' in s.lower() or 'map' in s.lower() or 'w' in s.lower()):
                    found = s
                    break
    if found:
        bg_map[bg_id] = found

print('Extracted bg_map entries:', len(bg_map))
for k, v in sorted(bg_map.items()):
    print(f'  bgId {k:2d} -> {v}')
with open('analysis/bg_map.json', 'w') as f:
    json.dump(bg_map, f, indent=2)

print('\n--- Sample Level Footers ---')
for lvl in [0, 1, 2, 3, 5, 19, 51, 52, 101, 102, 151, 152]:
    b = open(f'extracted/assets/game/levels/level{lvl}.txt', 'rb').read()
    footer = b[-540:]
    bgId, = struct.unpack_from('<i', footer, 36)
    sx, sy = struct.unpack_from('<2i', footer, 56)
    print(f'  level{lvl:3d}: bgId={bgId:2d} ({bg_map.get(bgId, "?"):35s}) spawn=({sx}, {sy})')
