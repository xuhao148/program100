#!/usr/bin/env python3
"""Generate C declarations and SH tail-jump stubs from sdk/api.json.

The manifest contains addresses, signatures and runtime relocation offsets.
"""
from pathlib import Path
import json

root = Path(__file__).resolve().parents[1]
entries = json.loads((root / 'sdk/api.json').read_text())
include = root / 'sdk/include/cw'
include.mkdir(parents=True, exist_ok=True)
header = ['/* Community names, CG100 OS 2.00, 32-bit big-endian SH Hitachi ABI. */',
          '#ifndef CW_PROGRAM_API_H', '#define CW_PROGRAM_API_H',
          '#include <stddef.h>', '#include <stdint.h>',
          '#ifdef __cplusplus', 'extern "C" {', '#endif']
assembly = ['/* SH tail-jump stubs generated from sdk/api.json. */']
runtime = []
for entry in entries:
    name = entry['name']
    signature = entry['type'].replace('(*)', ' ' + name, 1)
    assert signature != entry['type'], entry
    location = ('runtime relocation, offset 0x%x' % entry['runtime_offset']
                if 'runtime_offset' in entry else 'OS 2.00 ROM 0x%08X' % entry['address'])
    header.extend(['', '/* ' + location + '; opaque pointers retain the caller-owned native layout. */', signature + ';'])
    if entry.get('note'):
        header.insert(-1, '/* ' + entry['note'] + ' */')
    assembly.extend(['', '.section .text.' + name + ',"ax",@progbits',
                     '.align 2', '.global _' + name, '.type _' + name + ',@function', '_' + name + ':'])
    if 'runtime_offset' in entry:
        runtime.append(name)
        assembly.extend([' mov.l .Ltarget_' + name + ',r0', ' mov.l @r0,r0'])
        target = '_cw_target_' + name
    else:
        assembly.append(' mov.l .Ltarget_' + name + ',r0')
        target = '0x%08x' % entry['address']
    assembly.extend([' jmp @r0', ' nop', '.size _' + name + ',.-_' + name,
                     '.align 2', '.Ltarget_' + name + ':', ' .long ' + target])
header.extend(['', '/* Bind only after relocation and instruction-cache synchronization. */',
               'void CW_BindRuntimeFunctions(uintptr_t relocated_base);',
               '#ifdef __cplusplus', '}', '#endif', '#endif', ''])
(include / 'program_api.h').write_text('\n'.join(header))
(root / 'sdk/src/stubs.S').write_text('\n'.join(assembly) + '\n')
binding = ['#include "cw/program_api.h"']
for name in runtime:
    binding.append('uintptr_t cw_target_' + name + ';')
binding.extend(['void CW_BindRuntimeFunctions(uintptr_t relocated_base)', '{'])
for entry in entries:
    if 'runtime_offset' in entry:
        binding.append('    cw_target_' + entry['name'] + ' = relocated_base + 0x%xu;' % entry['runtime_offset'])
binding.append('}')
(root / 'sdk/src/runtime_binding.c').write_text('\n'.join(binding) + '\n')
print('Generated', len(entries), 'declarations/stubs, including', len(runtime), 'runtime slots')
