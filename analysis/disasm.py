import struct
import sys

class ElfArmAnalyzer:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        e_shoff, = struct.unpack_from('<I', self.data, 32)
        e_shentsize, e_shnum, e_shstrndx = struct.unpack_from('<HHH', self.data, 46)
        def sh(idx):
            return struct.unpack_from('<10I', self.data, e_shoff + idx * e_shentsize)
        shstr_sec = sh(e_shstrndx)
        shstr = self.data[shstr_sec[4]:shstr_sec[4]+shstr_sec[5]]
        def get_str(tbl, idx):
            end = tbl.find(b'\x00', idx)
            return tbl[idx:end].decode('utf-8', 'replace')
        self.sections = {}
        for i in range(e_shnum):
            s = sh(i)
            self.sections[get_str(shstr, s[0])] = {
                'type': s[1], 'addr': s[3], 'off': s[4], 'size': s[5], 'entsize': s[9]
            }
        # Symbols
        sym_sec = self.sections['.dynsym']
        str_sec = self.sections['.dynstr']
        strb = self.data[str_sec['off']:str_sec['off']+str_sec['size']]
        self.sym_list = []
        self.addr_to_sym = {}
        self.name_to_sym = {}
        for i in range(sym_sec['size'] // 16):
            st_name, st_value, st_size, st_info, st_other, st_shndx = struct.unpack_from('<IIIbbH', self.data, sym_sec['off'] + i*16)
            nm = get_str(strb, st_name)
            self.sym_list.append((st_value, st_size, st_info & 0xf, st_shndx, nm))
            if nm and st_shndx != 0:
                clean_addr = st_value & ~1
                self.addr_to_sym[clean_addr] = nm
                self.name_to_sym[nm] = (st_value, st_size)

        # Relocations (.rel.plt and .rel.dyn)
        self.relocs = {}
        for rname in ['.rel.plt', '.rel.dyn']:
            if rname in self.sections:
                rs = self.sections[rname]
                for i in range(rs['size'] // 8):
                    r_offset, r_info = struct.unpack_from('<II', self.data, rs['off'] + i*8)
                    r_sym = r_info >> 8
                    r_type = r_info & 0xff
                    if r_sym < len(self.sym_list):
                        self.relocs[r_offset] = (r_type, self.sym_list[r_sym][4])

        # PLT stubs: in ARM ELF, .plt header is 20 bytes, each entry is 12 bytes
        if '.plt' in self.sections and '.rel.plt' in self.sections:
            plt = self.sections['.plt']
            rplt = self.sections['.rel.plt']
            n_plt = rplt['size'] // 8
            for i in range(n_plt):
                plt_addr = plt['addr'] + 20 + i * 12
                r_offset, r_info = struct.unpack_from('<II', self.data, rplt['off'] + i*8)
                r_sym = r_info >> 8
                if r_sym < len(self.sym_list):
                    self.addr_to_sym[plt_addr] = self.sym_list[r_sym][4] + '@plt'

    def vaddr_to_off(self, vaddr):
        for name, s in self.sections.items():
            if s['type'] == 8: # NOBITS (.bss)
                continue
            if s['addr'] <= vaddr < s['addr'] + s['size']:
                return s['off'] + (vaddr - s['addr'])
        return None

    def read_u16(self, vaddr):
        off = self.vaddr_to_off(vaddr)
        if off is None: return None
        return struct.unpack_from('<H', self.data, off)[0]

    def read_u32(self, vaddr):
        off = self.vaddr_to_off(vaddr)
        if off is None: return None
        return struct.unpack_from('<I', self.data, off)[0]

    def read_cstr(self, vaddr, maxlen=80):
        off = self.vaddr_to_off(vaddr)
        if off is None: return None
        chunk = self.data[off:off+maxlen]
        end = chunk.find(b'\x00')
        if end == -1: end = len(chunk)
        s = chunk[:end]
        if all(32 <= c < 127 or c in (9, 10, 13) for c in s) and len(s) > 0:
            return s.decode('ascii')
        return None

    def annotate_val(self, val):
        notes = []
        if val in self.relocs:
            notes.append(f'reloc:{self.relocs[val][1]}')
        if val in self.addr_to_sym:
            notes.append(f'sym:{self.addr_to_sym[val]}')
        if (val & ~1) in self.addr_to_sym and val not in self.addr_to_sym:
            notes.append(f'sym:{self.addr_to_sym[val & ~1]}')
        cs = self.read_cstr(val)
        if cs:
            notes.append(f'str:{cs!r}')
        # Also check float
        flt = struct.unpack('<f', struct.pack('<I', val))[0]
        if 1e-5 < abs(flt) < 1e6:
            notes.append(f'f32={flt:.6g}')
        return ', '.join(notes)

    def disasm_func(self, name_or_addr, max_insns=300):
        if isinstance(name_or_addr, str):
            matches = [k for k in self.name_to_sym if name_or_addr in k]
            if not matches:
                print('No match for', name_or_addr)
                return
            nm = matches[0]
            vaddr, size = self.name_to_sym[nm]
            print(f'=== {nm} @ 0x{vaddr:08x} (size={size}) ===')
        else:
            vaddr = name_or_addr
            size = max_insns * 2
            print(f'=== 0x{vaddr:08x} ===')

        pc = vaddr & ~1
        end = pc + (size if size > 0 else max_insns * 2)
        regs = ['r0','r1','r2','r3','r4','r5','r6','r7','r8','r9','r10','r11','r12','sp','lr','pc']
        conds = ['eq','ne','cs','cc','mi','pl','vs','vc','hi','ls','ge','lt','gt','le','al','']

        count = 0
        while pc < end and count < max_insns:
            hw = self.read_u16(pc)
            if hw is None: break
            # Check 32-bit Thumb-2 instruction
            is32 = (hw >> 11) in (0b11101, 0b11110, 0b11111)
            if is32:
                hw2 = self.read_u16(pc + 2)
                if hw2 is None: break
                insn_str = self._dec32(pc, hw, hw2, regs, conds)
                print(f'  {pc:08x}: {hw:04x} {hw2:04x}  {insn_str}')
                pc += 4
            else:
                insn_str = self._dec16(pc, hw, regs, conds)
                print(f'  {pc:08x}: {hw:04x}       {insn_str}')
                pc += 2
            count += 1

    def _dec16(self, pc, hw, regs, conds):
        op = hw >> 11
        if op == 0b00011:
            opc = (hw >> 9) & 3
            rn = (hw >> 3) & 7
            rd = hw & 7
            rm_imm = (hw >> 6) & 7
            mn = ['add', 'sub', 'add', 'sub'][opc]
            arg = regs[rm_imm] if opc < 2 else f'#{rm_imm}'
            return f'{mn} {regs[rd]}, {regs[rn]}, {arg}'
        if (hw >> 13) == 0b000:
            opc = (hw >> 11) & 3
            imm5 = (hw >> 6) & 0x1f
            rm = (hw >> 3) & 7
            rd = hw & 7
            mn = ['lsls', 'lsrs', 'asrs'][opc]
            return f'{mn} {regs[rd]}, {regs[rm]}, #{imm5}'
        if (hw >> 13) == 0b001:
            opc = (hw >> 11) & 3
            rdn = (hw >> 8) & 7
            imm8 = hw & 0xff
            mn = ['movs', 'cmp', 'adds', 'subs'][opc]
            return f'{mn} {regs[rdn]}, #{imm8} (0x{imm8:x})'
        if (hw >> 10) == 0b010000:
            opc = (hw >> 6) & 0xf
            rm = (hw >> 3) & 7
            rdn = hw & 7
            mns = ['ands','eors','lsls','lsrs','asrs','adcs','sbcs','rors','tst','rsbs','cmp','cmn','orrs','muls','bics','mvns']
            return f'{mns[opc]} {regs[rdn]}, {regs[rm]}'
        if (hw >> 10) == 0b010001:
            opc = (hw >> 8) & 3
            dn = (hw >> 7) & 1
            rm = (hw >> 3) & 0xf
            rdn = ((dn << 3) | (hw & 7))
            if opc == 3:
                return f'blx {regs[rm]}' if (hw & 0x80) else f'bx {regs[rm]}'
            mn = ['add', 'cmp', 'mov'][opc]
            return f'{mn} {regs[rdn]}, {regs[rm]}'
        if (hw >> 11) == 0b01001:
            rt = (hw >> 8) & 7
            imm8 = (hw & 0xff) * 4
            target = ((pc + 4) & ~3) + imm8
            val = self.read_u32(target)
            note = self.annotate_val(val) if val is not None else ''
            vstr = f'0x{val:08x}' if val is not None else '?'
            return f'ldr {regs[rt]}, [pc, #{imm8}] ; @{target:08x}={vstr} {note}'
        if (hw >> 12) == 0b0101:
            opc = (hw >> 9) & 7
            rm = (hw >> 6) & 7
            rn = (hw >> 3) & 7
            rt = hw & 7
            mns = ['str', 'strh', 'strb', 'ldrsb', 'ldr', 'ldrh', 'ldrb', 'ldrsh']
            return f'{mns[opc]} {regs[rt]}, [{regs[rn]}, {regs[rm]}]'
        if (hw >> 12) in (0b0110, 0b0111, 0b1000):
            b = (hw >> 12) == 0b0111
            h = (hw >> 12) == 0b1000
            l = (hw >> 11) & 1
            imm5 = (hw >> 6) & 0x1f
            rn = (hw >> 3) & 7
            rt = hw & 7
            if b:
                mn = 'ldrb' if l else 'strb'
                off = imm5
            elif h:
                mn = 'ldrh' if l else 'strh'
                off = imm5 * 2
            else:
                mn = 'ldr' if l else 'str'
                off = imm5 * 4
            return f'{mn} {regs[rt]}, [{regs[rn]}, #{off}]'
        if (hw >> 12) == 0b1001:
            l = (hw >> 11) & 1
            rt = (hw >> 8) & 7
            imm8 = (hw & 0xff) * 4
            mn = 'ldr' if l else 'str'
            return f'{mn} {regs[rt]}, [sp, #{imm8}]'
        if (hw >> 12) == 0b1010:
            sp_flag = (hw >> 11) & 1
            rd = (hw >> 8) & 7
            imm8 = (hw & 0xff) * 4
            if sp_flag:
                return f'add {regs[rd]}, sp, #{imm8}'
            target = ((pc + 4) & ~3) + imm8
            return f'add {regs[rd]}, pc, #{imm8} ; 0x{target:08x}'
        if (hw >> 12) == 0b1011:
            if (hw >> 9) & 7 == 0b010:
                m = (hw >> 8) & 1
                rlist = [regs[i] for i in range(8) if hw & (1<<i)]
                if m: rlist.append('lr')
                return f'push {{{", ".join(rlist)}}}'
            if (hw >> 9) & 7 == 0b110:
                p = (hw >> 8) & 1
                rlist = [regs[i] for i in range(8) if hw & (1<<i)]
                if p: rlist.append('pc')
                return f'pop {{{", ".join(rlist)}}}'
            if (hw >> 8) == 0b10110000:
                s = (hw >> 7) & 1
                imm = (hw & 0x7f) * 4
                return f'{"sub" if s else "add"} sp, #{imm}'
            if (hw & 0xf500) == 0xb100:
                nz = (hw >> 11) & 1
                i = (hw >> 9) & 1
                imm5 = (hw >> 3) & 0x1f
                rn = hw & 7
                off = (i << 6) | (imm5 << 1)
                return f'{"cbnz" if nz else "cbz"} {regs[rn]}, 0x{pc+4+off:08x}'
        if (hw >> 12) == 0b1101:
            cond = (hw >> 8) & 0xf
            if cond < 14:
                imm8 = hw & 0xff
                if imm8 & 0x80: imm8 -= 256
                return f'b{conds[cond]} 0x{pc+4+imm8*2:08x}'
        if (hw >> 11) == 0b11100:
            imm11 = hw & 0x7ff
            if imm11 & 0x400: imm11 -= 2048
            return f'b 0x{pc+4+imm11*2:08x}'
        return f'.short 0x{hw:04x}'

    def _dec32(self, pc, hw1, hw2, regs, conds):
        # BL / BLX / B.W
        if (hw1 & 0xf800) == 0xf000 and (hw2 & 0x8000) == 0x8000:
            s = (hw1 >> 10) & 1
            j1 = (hw2 >> 13) & 1
            j2 = (hw2 >> 11) & 1
            if (hw2 & 0xd000) in (0xd000, 0xc000): # BL or BLX
                i1 = 1 ^ (j1 ^ s)
                i2 = 1 ^ (j2 ^ s)
                imm10 = hw1 & 0x3ff
                imm11 = hw2 & 0x7ff
                imm = (s << 24) | (i1 << 23) | (i2 << 22) | (imm10 << 12) | (imm11 << 1)
                if s: imm -= (1 << 25)
                is_bl = (hw2 & 0x1000) != 0
                base = pc + 4 if is_bl else ((pc + 4) & ~3)
                target = base + imm
                sym = self.addr_to_sym.get(target & ~1, '')
                mn = 'bl' if is_bl else 'blx'
                return f'{mn} 0x{target:08x}' + (f' ; {sym}' if sym else '')
            if (hw2 & 0xd000) == 0x9000: # B.W unconditional
                i1 = 1 ^ (j1 ^ s)
                i2 = 1 ^ (j2 ^ s)
                imm10 = hw1 & 0x3ff
                imm11 = hw2 & 0x7ff
                imm = (s << 24) | (i1 << 23) | (i2 << 22) | (imm10 << 12) | (imm11 << 1)
                if s: imm -= (1 << 25)
                target = pc + 4 + imm
                sym = self.addr_to_sym.get(target & ~1, '')
                return f'b.w 0x{target:08x}' + (f' ; {sym}' if sym else '')
            if (hw2 & 0xd000) == 0x8000: # B<cond>.W
                cond = (hw1 >> 6) & 0xf
                imm6 = hw1 & 0x3f
                imm11 = hw2 & 0x7ff
                imm = (s << 20) | (j2 << 19) | (j1 << 18) | (imm6 << 12) | (imm11 << 1)
                if s: imm -= (1 << 21)
                return f'b{conds[cond]}.w 0x{pc+4+imm:08x}'
        # MOVW / MOVT
        if (hw1 & 0xfb00) == 0xf200 and (hw2 & 0x8000) == 0:
            op = (hw1 >> 4) & 0xf
            if op in (0x4, 0xc): # movw / movt
                i = (hw1 >> 10) & 1
                imm4 = hw1 & 0xf
                imm3 = (hw2 >> 12) & 7
                rd = (hw2 >> 8) & 0xf
                imm8 = hw2 & 0xff
                imm16 = (imm4 << 12) | (i << 11) | (imm3 << 8) | imm8
                mn = 'movw' if op == 0x4 else 'movt'
                return f'{mn} {regs[rd]}, #0x{imm16:x}'
        # PUSH.W / POP.W
        if hw1 == 0xe92d:
            rlist = [regs[i] for i in range(16) if hw2 & (1<<i)]
            return f'push.w {{{", ".join(rlist)}}}'
        if hw1 == 0xe8bd:
            rlist = [regs[i] for i in range(16) if hw2 & (1<<i)]
            return f'pop.w {{{", ".join(rlist)}}}'
        # LDR/STR (imm12)
        if (hw1 & 0xfe00) == 0xf800 and (hw1 & 0x0080):
            u = (hw1 >> 7) & 1
            l = (hw1 >> 4) & 1
            size = (hw1 >> 5) & 3
            rn = hw1 & 0xf
            rt = (hw2 >> 12) & 0xf
            imm12 = hw2 & 0xfff
            sz_s = ['b','h','',''][size]
            mn = ('ldr' if l else 'str') + sz_s + '.w'
            if rn == 15:
                target = ((pc + 4) & ~3) + (imm12 if u else -imm12)
                val = self.read_u32(target)
                note = self.annotate_val(val) if val is not None else ''
                vstr = f'0x{val:08x}' if val is not None else '?'
                return f'{mn} {regs[rt]}, [pc, #{imm12 if u else -imm12}] ; @{target:08x}={vstr} {note}'
            return f'{mn} {regs[rt]}, [{regs[rn]}, #{imm12}]'
        return f'.word32 0x{hw1:04x}{hw2:04x}'

if __name__ == '__main__':
    a = ElfArmAnalyzer('extracted/lib/armeabi/lib_mini_dash_ndk.so')
    a.disasm_func(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 120)
