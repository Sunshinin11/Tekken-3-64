/* Texturas e tabelas do jogo. Nada disso esta no repositorio: tools/extract_disc.py tira cada bloco do disco do dono. */
#include "boot_assets.h"

/* generated identified font/VAB resources; see tools/prepare_boot_resources.py */

static const union
{
    uint8 data[108818];
    uint32 alignment;
} font_archive_storage = {{
#embed "font_archive.bin"
}};

static const union
{
    uint8 data[4640];
    uint32 alignment;
} bank0_header_storage = {{
#embed "bank0_header.bin"
}};

/* corpo do banco de som do PS1: o som do N64 vai convertido (snd.c), so o tamanho minimo fica */
static const union
{
    uint8 data[16];
    uint32 alignment;
} bank0_body_storage = {{0}};

static const union
{
    uint8 data[3616];
    uint32 alignment;
} bank1_header_storage = {{
#embed "bank1_header.bin"
}};

/* corpo do banco de som do PS1: o som do N64 vai convertido (snd.c), so o tamanho minimo fica */
static const union
{
    uint8 data[16];
    uint32 alignment;
} bank1_body_storage = {{0}};

const BOOT_RESOURCE boot_font_archive = {font_archive_storage.data, sizeof(font_archive_storage.data)};

const BOOT_SOUND_BANK boot_sound_banks[2] = {
    {{bank0_header_storage.data, sizeof(bank0_header_storage.data)}, {bank0_body_storage.data, sizeof(bank0_body_storage.data)}},
    {{bank1_header_storage.data, sizeof(bank1_header_storage.data)}, {bank1_body_storage.data, sizeof(bank1_body_storage.data)}},
};
