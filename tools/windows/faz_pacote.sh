#!/bin/bash
# faz_pacote.sh PASTA_DA_LIBDRAGON FFMPEG.EXE : monta o ZIP do gerador para Windows (roda no Linux; precisa do mingw-w64 e do zip)
# Antes: extract_disc.py, build_media.py e make (veja o README), que servem de referencia para conferir o programa em branco.
set -e; LD=$(realpath "$1"); FF=$(realpath "$2"); cd "$(dirname "$0")/../.."; R=$PWD; export N64_INST=${N64_INST:-/opt/libdragon}
M=x86_64-w64-mingw32; W=$R/build/win; P="$W/Tekken 3 64 - ROM Builder"; rm -rf "$W"; mkdir -p "$P/bin/intro" "$W/vazio/assets_raw/embed"
# ferramentas da libdragon
mkdir "$W/ld"; git -C "$LD" archive HEAD tools include src | tar x -C "$W/ld"
make -s -C "$W/ld/tools" -j"$(nproc)" CC=$M-gcc CXX=$M-g++ AR=$M-ar LDFLAGS="-static -s -pthread" mkdfs mkasset n64tool n64elfcompress audioconv64 ed64romconfig 2>/dev/null
for t in mkdfs/mkdfs mkasset/mkasset n64tool n64elfcompress/n64elfcompress audioconv64/audioconv64 ed64romconfig; do cp "$W/ld/tools/$t.exe" "$P/bin/"; done
# o programa do jogo com os blocos do disco em branco (0x5A)
cp -r Makefile src tools assets "$W/vazio/"
for f in assets_raw/embed/*.bin; do head -c "$(stat -c %s "$f")" /dev/zero | tr '\0' Z > "$W/vazio/$f"; done
make -s -C "$W/vazio" -j"$(nproc)" build/tekken3.elf >/dev/null; S=$N64_INST/bin/mips64-elf-strip
$S -o "$W/cheio.elf" build/tekken3.elf; $S -o "$P/bin/tekken3.elf" "$W/vazio/build/tekken3.elf"
python3 tools/windows/tabelas.py "$W/cheio.elf" "$P/bin/tekken3.elf" "$W/tabelas.h"
cp build/tekken3.sym "$P/bin/"; cp build/fs/intro/*.sprite "$P/bin/intro/"; cp "$FF" "$P/bin/ffmpeg.exe"
$M-gcc -O2 -I"$W" -static -s -o "$P/bin/builder.exe" tools/windows/builder.c -lcomdlg32 -lshell32
cp "tools/windows/BUILD ROM.bat" "$P/"; sed 's/$/\r/' tools/windows/README.txt > "$P/README.txt"
cd "$W"; rm -f ./*.zip; zip -9 -q -r "Tekken-3-64-ROM-Builder-Windows.zip" "Tekken 3 64 - ROM Builder"; ls -la ./*.zip
