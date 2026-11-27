#!/bin/sh
set -eu
cd "$(dirname "$0")"

cross_prefix=${CROSS_COMPILE:-sh-elf-}
python_bin=${PYTHON:-python3}
fxgxa_bin=${FXGXA:-fxgxa}
mkdir -p build
"$python_bin" tools/generate-sdk.py
flags='-mb -m4a-nofpu -mhitachi -nostdlib -ffreestanding -fno-builtin -Os -Wall -Wextra -Werror -ffunction-sections -fdata-sections -Isrc -Isdk/include -DBASIC_WORKSPACE_BYTES=0x1000u'
"${cross_prefix}gcc" $flags -c sdk/src/stubs.S -o build/cw_stubs.o
"${cross_prefix}gcc" $flags -c sdk/src/runtime_binding.c -o build/cw_runtime_binding.o
"${cross_prefix}ar" rcs build/libprogram100.a build/cw_stubs.o build/cw_runtime_binding.o
objects=''
for name in basic_runtime basic_programs basic_session basic_characters basic_catalog basic_editor basic_text_files program_app basic_native_port; do
    "${cross_prefix}gcc" $flags -c "src/$name.c" -o "build/$name.o"
    objects="$objects build/$name.o"
done
"${cross_prefix}gcc" $flags -c src/crt0.S -o build/crt0.o
"${cross_prefix}gcc" $flags -T link.ld -Wl,--gc-sections,--defsym=__program_stack_bytes=0x40000,-Map,build/Program100.map build/crt0.o $objects -Lbuild -lprogram100 -lgcc -o build/Program100.elf
"${cross_prefix}objcopy" -O binary build/Program100.elf build/Program100.bin
"${cross_prefix}nm" -n build/Program100.elf > build/Program100.symbols
"${cross_prefix}objdump" -d build/Program100.elf > build/Program100.asm
"${cross_prefix}size" build/Program100.elf
"$fxgxa_bin" --g3a -n Program100 -o build/Program100.g3a build/Program100.bin
"$python_bin" tools/finalize.py
"$python_bin" tools/verify-sdk.py
