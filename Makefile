# Tekken 3 para Nintendo 64. Antes: tools/extract_disc.py e tools/build_media.py (veja o README).
N64_INST ?= /opt/libdragon
export N64_INST
B := build
O := $(B)/o
BIN := $(N64_INST)/bin
INC := $(N64_INST)/mips64-elf/include
LIB := $(N64_INST)/mips64-elf/lib
CC := $(BIN)/mips64-elf-gcc
MAKEFLAGS += --no-builtin-rules

ARCH := -march=vr4300 -mtune=vr4300 -mabi=o64
OPT := -O2 -g -w -std=gnu11 -ffast-math -ftrapping-math -fno-associative-math -fno-strict-aliasing -falign-functions=32 -ffunction-sections -fdata-sections
COMUM := $(ARCH) $(OPT) -I$(INC)/newlib_overrides -I$(INC) -include ktls.h -DN64 -MMD -MP

# codigo do jogo: caracter sem sinal e contas inteiras que dao a volta, como no compilador original
JOGO := $(COMUM) -funsigned-char -fwrapv -fms-extensions -include src/n64/cfg.h -Isrc/game -Isrc/psx -Isrc/n64 --embed-dir=assets_raw/embed \
	-DXPORT_NATIVE -DXPORT_DISABLE_FUNCTION_MARKERS -DFIELD_RATE=60 -DXPORT_NATIVE_VM=1 -DXPORT_NATIVE_VAB=1 -DXPORT_NATIVE_SEQUENCE=1 -DXPORT_LIBSND_GUEST_CALLBACKS=0 -DWND_WIDTH=960 -DWND_HEIGHT=720
# codigo do N64
NATIVO := $(COMUM) -DLIBDRAGON_PREVIEW=2 -D__N64__

SRC_JOGO := $(wildcard src/game/*.c) $(addprefix src/n64/,sistema.c contas.c som_vazio.c vazio.c)
SRC_N64 := $(addprefix src/n64/,plat.c gfx.c vp.c snd.c mov.c pak.c varre.c logo.c)
RSP := rsp_t3gpu rsp_t3vp rsp_t3fig
OBJS := $(patsubst src/%.c,$(O)/%.o,$(SRC_JOGO) $(SRC_N64)) $(RSP:%=$(O)/n64/%.o)

ROM := tekken3_64.z64
LIMITE := 67108864

all: $(ROM)

$(patsubst src/%.c,$(O)/%.o,$(SRC_JOGO)): $(O)/%.o: src/%.c
	@mkdir -p $(@D); echo "  CC  $<"; $(CC) $(JOGO) -c $< -o $@
$(patsubst src/%.c,$(O)/%.o,$(SRC_N64)): $(O)/%.o: src/%.c
	@mkdir -p $(@D); echo "  CC  $<"; $(CC) $(NATIVO) -c $< -o $@

# microcodigos: texto, dados e meta de cada um viram simbolos do programa
$(RSP:%=$(O)/n64/%.o): $(O)/n64/%.o: src/n64/%.S
	@mkdir -p $(@D); echo "  RSP $<"
	@$(CC) -march=mips1 -mabi=32 -Wa,--fatal-warnings -I$(INC) -L$(LIB) -nostartfiles -Wl,-Trsp.ld -Wl,--gc-sections -o $(O)/$*.elf $<
	@cd $(O) && for s in text data meta; do \
		$(BIN)/mips64-elf-objcopy -O binary -j .$$s $$([ $$s = meta ] && echo --set-section-flags .meta=alloc,load) $*.elf $*_$$s.bin; \
		[ -s $*_$$s.bin ] || printf '\0' > $*_$$s.bin; \
		$(BIN)/mips64-elf-objcopy -I binary -O elf32-bigmips -B mips4300 --redefine-sym _binary_$*_$${s}_bin_start=$*_$${s}_start --redefine-sym _binary_$*_$${s}_bin_end=$*_$${s}_end \
			--redefine-sym _binary_$*_$${s}_bin_size=$*_$${s}_size --set-section-alignment .data=16 $*_$$s.bin $*_$$s.oo; done
	@$(BIN)/mips64-elf-ld -relocatable $(O)/$*_text.oo $(O)/$*_data.oo $(O)/$*_meta.oo -o $@

$(B)/tekken3.elf: $(OBJS) src/n64/t3.ld src/n64/hot.ld
	@echo "  LD  $@"
	@$(BIN)/mips64-elf-g++ $(ARCH) -o $@ $(OBJS) -L$(LIB) -Wl,-g -Wl,-ldragon -lc -lm -Wl,-ldragonsys -Wl,-Tsrc/n64/t3.ld -Wl,--defsym=VRAM=texmem -Wl,--gc-sections \
		-Wl,--section-ordering-file=src/n64/hot.ld -Wl,--wrap=__do_global_ctors -Wl,--wrap=malloc -Wl,--wrap=memalign -Wl,--wrap=realloc -Wl,--wrap=free -Wl,-Map=$(B)/tekken3.map
	@$(BIN)/mips64-elf-size $@

$(B)/fs/intro/%.sprite: assets/intro/%.png
	@mkdir -p $(@D); $(BIN)/mksprite -f I8 -o $(@D) $<

$(B)/tekken3.dfs: $(patsubst assets/intro/%.png,$(B)/fs/intro/%.sprite,$(wildcard assets/intro/*.png)) $(wildcard $(B)/fs/*/*) $(B)/fs/sfx.tab
	@echo "  DFS $@"; $(BIN)/mkdfs $@ $(B)/fs >/dev/null

$(ROM): $(B)/tekken3.elf $(B)/tekken3.dfs
	@rm -rf $(B)/cz; mkdir -p $(B)/cz; $(BIN)/n64elfcompress -o $(B)/cz -c 2 $< >/dev/null; $(BIN)/n64sym $< $(B)/tekken3.sym >/dev/null
	@$(BIN)/n64tool --title "Tekken 3" --toc --output $@ --align 256 $(B)/cz/tekken3.elf --align 8 $(B)/tekken3.sym --align 8 $(B)/tekken3.dfs
	@$(BIN)/ed64romconfig --savetype none --expansionpak required --controller1 n64,pak=controller $@
	@t=$$(wc -c < $@); echo "  ROM $@: $$t bytes"; [ $$t -le $(LIMITE) ] || { echo "passou de 64 MB"; rm $@; exit 1; }

$(B)/fs/sfx.tab:
	@echo "faltam os dados: rode tools/extract_disc.py e tools/build_media.py"; exit 1

clean:
	rm -rf $(O) $(B)/tekken3.* $(B)/cz $(ROM)

-include $(OBJS:.o=.d)
.PHONY: all clean
