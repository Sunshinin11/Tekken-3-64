/* Texturas e tabelas do jogo. Nada disso esta no repositorio: tools/extract_disc.py tira cada bloco do disco do dono. */
#include "gallery_assets.h"

/* identified TIM archives and VAB resources; no overlay code image */

static const union
{
    uint8 data[28192];
    uint32 alignment;
} gallery_tex0_storage = {{
#embed "gallery_tex0.bin"
}};

static const union
{
    uint8 data[1960];
    uint32 alignment;
} gallery_tex1_storage = {{
#embed "gallery_tex1.bin"
}};

static const union
{
    uint8 data[28448];
    uint32 alignment;
} gallery_tex2_storage = {{
#embed "gallery_tex2.bin"
}};

static const union
{
    uint8 data[1960];
    uint32 alignment;
} gallery_tex3_storage = {{
#embed "gallery_tex3.bin"
}};

static const union
{
    uint8 data[28192];
    uint32 alignment;
} gallery_tex4_storage = {{
#embed "gallery_tex4.bin"
}};

static const union
{
    uint8 data[2056];
    uint32 alignment;
} gallery_tex5_storage = {{
#embed "gallery_tex5.bin"
}};

static const union
{
    uint8 data[4384];
    uint32 alignment;
} gallery_tex6_storage = {{
#embed "gallery_tex6.bin"
}};

static const union
{
    uint8 data[384];
    uint32 alignment;
} gallery_tex7_storage = {{
#embed "gallery_tex7.bin"
}};

static const union
{
    uint8 data[4600];
    uint32 alignment;
} credits_tex0_storage = {{
#embed "credits_tex0.bin"
}};

static const union
{
    uint8 data[7624];
    uint32 alignment;
} credits_tex1_storage = {{
#embed "credits_tex1.bin"
}};

static const union
{
    uint8 data[5914];
    uint32 alignment;
} credits_tex2_storage = {{
#embed "credits_tex2.bin"
}};

static const union
{
    uint8 data[195852];
    uint32 alignment;
} gallery_tex_archive_storage = {{
#embed "gallery_tex_archive.bin"
}};

static const union
{
    uint8 data[3104];
    uint32 alignment;
} credits_vab_header_storage = {{
#embed "credits_vab_header.bin"
}};

/* corpo do banco de som do PS1: o som do N64 vai convertido (snd.c), so o tamanho minimo fica */
static const union
{
    uint8 data[16];
    uint32 alignment;
} credits_vab_body_storage = {{0}};

const GALLERY_RESOURCE gallery_tex_assets[8] = {
    {gallery_tex0_storage.data, sizeof(gallery_tex0_storage.data)},
    {gallery_tex1_storage.data, sizeof(gallery_tex1_storage.data)},
    {gallery_tex2_storage.data, sizeof(gallery_tex2_storage.data)},
    {gallery_tex3_storage.data, sizeof(gallery_tex3_storage.data)},
    {gallery_tex4_storage.data, sizeof(gallery_tex4_storage.data)},
    {gallery_tex5_storage.data, sizeof(gallery_tex5_storage.data)},
    {gallery_tex6_storage.data, sizeof(gallery_tex6_storage.data)},
    {gallery_tex7_storage.data, sizeof(gallery_tex7_storage.data)},
};

const GALLERY_RESOURCE credits_texs[3] = {
    {credits_tex0_storage.data, sizeof(credits_tex0_storage.data)},
    {credits_tex1_storage.data, sizeof(credits_tex1_storage.data)},
    {credits_tex2_storage.data, sizeof(credits_tex2_storage.data)},
};

const GALLERY_RESOURCE gallery_tex_archive = {gallery_tex_archive_storage.data, sizeof(gallery_tex_archive_storage.data)};

const GALLERY_RESOURCE credits_vab_header = {credits_vab_header_storage.data, sizeof(credits_vab_header_storage.data)};

const GALLERY_RESOURCE credits_vab_body = {credits_vab_body_storage.data, sizeof(credits_vab_body_storage.data)};
