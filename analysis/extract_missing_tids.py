import sys, json
sys.path.insert(0, 'analysis')
from disasm import ElfArmAnalyzer
a = ElfArmAnalyzer('extracted/lib/armeabi/lib_mini_dash_ndk.so')

# Check occurrences of offsets tid*120 for the missing tids in literal pools of Load* functions
missing = [0, 47, 56, 57, 58, 80, 95, 96, 97, 99, 116, 183, 206, 215, 216, 220, 223, 224, 340, 400, 409, 441, 460, 472, 476, 477, 478, 494, 505, 598, 602, 651, 739, 743]
target_offs = {t * 120: t for t in missing}
# Also frame 1 (t*120+4)
for t in missing:
    target_offs[t * 120 + 4] = t

load_fns = ['_Z16LoadBasicSpritesv', '_Z19LoadCommonWorldDatav', '_Z10LoadWorld1v', '_Z10LoadWorld2v', '_Z10LoadWorld3v', '_Z17LoadWorldTutorialv', '_Z15LoadBonusWorldsv', '_Z17LoadWorld_Level_0v']

for fn in load_fns:
    vaddr, size = a.name_to_sym[fn]
    pc = vaddr & ~1; end = pc + size
    hits = []
    # Find any ldr reg, [pc, #imm] whose literal value is in target_offs
    for addr in range(pc, end, 2):
        hw = a.read_u16(addr)
        if hw is None: break
        if (hw >> 11) == 0b01001:
            val = a.read_u32(((addr + 4) & ~3) + (hw & 0xff) * 4)
            if val in target_offs:
                tid = target_offs[val]
                # Look back 40 bytes for a PC-relative string
                s_found = None
                for back in range(addr - 4, max(pc, addr - 90), -2):
                    bhw = a.read_u16(back)
                    if bhw is not None and (bhw >> 8) == 0b01000100 and ((bhw >> 3) & 0xf) == 15:
                        rdn = ((bhw >> 4) & 8) | (bhw & 7)
                        # Look back up to 12 bytes for ldr rdn, [pc, #imm]
                        for b2 in range(back - 2, max(pc, back - 24), -2):
                            bhw2 = a.read_u16(b2)
                            if bhw2 is not None and (bhw2 >> 11) == 0b01001 and ((bhw2 >> 8) & 7) == rdn:
                                lv = a.read_u32(((b2 + 4) & ~3) + (bhw2 & 0xff) * 4)
                                cs = a.read_cstr((back + 4 + lv) & 0xffffffff)
                                if cs and len(cs) >= 2:
                                    s_found = cs
                                    break
                        if s_found: break
                hits.append((tid, val - tid*120, s_found))
    if hits:
        print(f'{fn}:')
        for tid, rem, s in sorted(set(hits)):
            print(f'  tid={tid:4d} (+{rem}) -> {s}')
