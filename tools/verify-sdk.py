#!/usr/bin/env python3
"""Check source dispatch coverage and the actual linked tail-stub ABI.

This checks code generation, not transport integrity or firmware identity.
"""
from pathlib import Path
import json
import re
import struct

root = Path(__file__).resolve().parents[1]
entries = json.loads((root / 'sdk/api.json').read_text())
for source in (root / 'src').glob('*.c'):
    text = source.read_text()
    assert not re.search(r'\bFN\s*\(', text), source
    assert not re.search(r'\(\s*\*\s*\)\s*\([^;\n]*\)\s*\)\s*\(\s*uintptr_t', text), source
symbols = {}
for line in (root / 'build/Program100.symbols').read_text().splitlines():
    parts = line.split()
    if len(parts) == 3:
        symbols[parts[2]] = int(parts[0], 16)
payload = (root / 'build/Program100.bin').read_bytes()
def half(address):
    return struct.unpack_from('>H', payload, address - 0x300000)[0]
def word(address):
    return struct.unpack_from('>I', payload, address - 0x300000)[0]

checked = []
for entry in entries:
    name = '_' + entry['name']
    if name not in symbols:  # gc-sections discards unused imports.
        continue
    address = symbols[name]
    instruction = half(address)
    assert instruction & 0xff00 == 0xd000, (name, 'expected PC-relative load into r0')
    literal = ((address + 4) & ~3) + (instruction & 255) * 4
    if 'runtime_offset' in entry:
        assert half(address + 2) == 0x6002, (name, 'expected slot dereference')
        assert word(literal) == symbols['_cw_target_' + entry['name']], name
        jump = address + 4
    else:
        assert word(literal) == entry['address'], name
        jump = address + 2
    assert half(jump) == 0x402b and half(jump + 2) == 0x0009, (name, 'expected jmp @r0; nop')
    # The complete stub above has no stack/PR/argument-register writes.
    checked.append(entry['name'])
assert len([n for n in checked if n.startswith('CW_Runtime_')]) == 4
result = {'declared_entries': len(entries), 'linked_stubs_checked': len(checked),
          'runtime_slots': 4, 'source_address_dispatches': 0,
          'g3a_bytes': (root / 'build/Program100.g3a').stat().st_size,
          'checked': checked}
(root / 'build/verification.json').write_text(json.dumps(result, indent=2) + '\n')
print('PASS:', len(checked), 'linked stubs; exact targets; unchanged SP, PR and r4-r7')
