/* Texturas e tabelas do jogo. Nada disso esta no repositorio: tools/extract_disc.py tira cada bloco do disco do dono. */
#include "frontend_assets.h"

/* identified presentation resources; no overlay CPU code */

static const union
{
    uint8 data[75501];
    uint32 alignment;
} frontend_menu_texs_storage = {{
#embed "frontend_menu_texs.bin"
}};

const FRONTEND_RESOURCE frontend_menu_texs = {frontend_menu_texs_storage.data, sizeof(frontend_menu_texs_storage.data)};

static const union
{
    uint8 data[972];
    uint32 alignment;
} frontend_default_tex_storage = {{
#embed "frontend_default_tex.bin"
}};

const FRONTEND_RESOURCE frontend_default_tex = {frontend_default_tex_storage.data, sizeof(frontend_default_tex_storage.data)};

static const union
{
    uint8 data[57];
    uint32 alignment;
} frontend_alternate_tex_storage = {{
#embed "frontend_alternate_tex.bin"
}};

const FRONTEND_RESOURCE frontend_alternate_tex = {frontend_alternate_tex_storage.data, sizeof(frontend_alternate_tex_storage.data)};

static const union
{
    uint8 data[22214];
    uint32 alignment;
} frontend_options_texs_storage = {{
#embed "frontend_options_texs.bin"
}};

const FRONTEND_RESOURCE frontend_options_texs = {frontend_options_texs_storage.data, sizeof(frontend_options_texs_storage.data)};

static const union
{
    uint8 data[71041];
    uint32 alignment;
} intro_transition_texs_storage = {{
#embed "intro_transition_texs.bin"
}};

const FRONTEND_RESOURCE intro_transition_texs = {intro_transition_texs_storage.data, sizeof(intro_transition_texs_storage.data)};

static const union
{
    uint8 data[182436];
    uint32 alignment;
} intro_showcase_texs_storage = {{
#embed "intro_showcase_texs.bin"
}};

const FRONTEND_RESOURCE intro_showcase_texs = {intro_showcase_texs_storage.data, sizeof(intro_showcase_texs_storage.data)};

static const union
{
    uint8 data[18068];
    uint32 alignment;
} intro_stage_cfg_storage = {{
#embed "intro_stage_cfg.bin"
}};

const FRONTEND_RESOURCE intro_stage_cfg = {intro_stage_cfg_storage.data, sizeof(intro_stage_cfg_storage.data)};

static const union
{
    uint8 data[87774];
    uint32 alignment;
} force_result_texs_storage = {{
#embed "force_result_texs.bin"
}};

const FRONTEND_RESOURCE force_result_texs = {force_result_texs_storage.data, sizeof(force_result_texs_storage.data)};

static const union
{
    uint8 data[127083];
    uint32 alignment;
} time_result_texs_storage = {{
#embed "time_result_texs.bin"
}};

const FRONTEND_RESOURCE time_result_texs = {time_result_texs_storage.data, sizeof(time_result_texs_storage.data)};

static const union
{
    uint8 data[69480];
    uint32 alignment;
} selection_texs_storage = {{
#embed "selection_texs.bin"
}};

const FRONTEND_RESOURCE selection_texs = {selection_texs_storage.data, sizeof(selection_texs_storage.data)};

static const union
{
    uint8 data[15487];
    uint32 alignment;
} selection_portrait_0_storage = {{
#embed "selection_portrait_0.bin"
}};

static const union
{
    uint8 data[13320];
    uint32 alignment;
} selection_portrait_1_storage = {{
#embed "selection_portrait_1.bin"
}};

static const union
{
    uint8 data[13731];
    uint32 alignment;
} selection_portrait_2_storage = {{
#embed "selection_portrait_2.bin"
}};

static const union
{
    uint8 data[17217];
    uint32 alignment;
} selection_portrait_3_storage = {{
#embed "selection_portrait_3.bin"
}};

static const union
{
    uint8 data[17117];
    uint32 alignment;
} selection_portrait_4_storage = {{
#embed "selection_portrait_4.bin"
}};

static const union
{
    uint8 data[15325];
    uint32 alignment;
} selection_portrait_5_storage = {{
#embed "selection_portrait_5.bin"
}};

static const union
{
    uint8 data[14119];
    uint32 alignment;
} selection_portrait_6_storage = {{
#embed "selection_portrait_6.bin"
}};

static const union
{
    uint8 data[14646];
    uint32 alignment;
} selection_portrait_7_storage = {{
#embed "selection_portrait_7.bin"
}};

static const union
{
    uint8 data[15869];
    uint32 alignment;
} selection_portrait_8_storage = {{
#embed "selection_portrait_8.bin"
}};

static const union
{
    uint8 data[15123];
    uint32 alignment;
} selection_portrait_9_storage = {{
#embed "selection_portrait_9.bin"
}};

static const union
{
    uint8 data[17382];
    uint32 alignment;
} selection_portrait_10_storage = {{
#embed "selection_portrait_10.bin"
}};

static const union
{
    uint8 data[19144];
    uint32 alignment;
} selection_portrait_11_storage = {{
#embed "selection_portrait_11.bin"
}};

static const union
{
    uint8 data[15361];
    uint32 alignment;
} selection_portrait_12_storage = {{
#embed "selection_portrait_12.bin"
}};

static const union
{
    uint8 data[14796];
    uint32 alignment;
} selection_portrait_13_storage = {{
#embed "selection_portrait_13.bin"
}};

static const union
{
    uint8 data[20642];
    uint32 alignment;
} selection_portrait_14_storage = {{
#embed "selection_portrait_14.bin"
}};

static const union
{
    uint8 data[17326];
    uint32 alignment;
} selection_portrait_15_storage = {{
#embed "selection_portrait_15.bin"
}};

static const union
{
    uint8 data[13021];
    uint32 alignment;
} selection_portrait_16_storage = {{
#embed "selection_portrait_16.bin"
}};

static const union
{
    uint8 data[14040];
    uint32 alignment;
} selection_portrait_17_storage = {{
#embed "selection_portrait_17.bin"
}};

static const union
{
    uint8 data[14299];
    uint32 alignment;
} selection_portrait_18_storage = {{
#embed "selection_portrait_18.bin"
}};

static const union
{
    uint8 data[17779];
    uint32 alignment;
} selection_portrait_19_storage = {{
#embed "selection_portrait_19.bin"
}};

static const union
{
    uint8 data[23958];
    uint32 alignment;
} selection_portrait_20_storage = {{
#embed "selection_portrait_20.bin"
}};

static const union
{
    uint8 data[4341];
    uint32 alignment;
} selection_portrait_21_storage = {{
#embed "selection_portrait_21.bin"
}};

static const union
{
    uint8 data[424];
    uint32 alignment;
} force_hud_tex_0_storage = {{
#embed "force_hud_tex_0.bin"
}};

static const union
{
    uint8 data[424];
    uint32 alignment;
} force_hud_tex_1_storage = {{
#embed "force_hud_tex_1.bin"
}};

static const union
{
    uint8 data[424];
    uint32 alignment;
} force_hud_tex_2_storage = {{
#embed "force_hud_tex_2.bin"
}};

static const union
{
    uint8 data[10652];
    uint32 alignment;
} score_tex_0_storage = {{
#embed "score_tex_0.bin"
}};

static const union
{
    uint8 data[10114];
    uint32 alignment;
} score_tex_1_storage = {{
#embed "score_tex_1.bin"
}};

static const union
{
    uint8 data[10596];
    uint32 alignment;
} score_tex_2_storage = {{
#embed "score_tex_2.bin"
}};

const FRONTEND_RESOURCE selection_portrait_assets[22] = {
    {selection_portrait_0_storage.data,  sizeof(selection_portrait_0_storage.data) },
    {selection_portrait_1_storage.data,  sizeof(selection_portrait_1_storage.data) },
    {selection_portrait_2_storage.data,  sizeof(selection_portrait_2_storage.data) },
    {selection_portrait_3_storage.data,  sizeof(selection_portrait_3_storage.data) },
    {selection_portrait_4_storage.data,  sizeof(selection_portrait_4_storage.data) },
    {selection_portrait_5_storage.data,  sizeof(selection_portrait_5_storage.data) },
    {selection_portrait_6_storage.data,  sizeof(selection_portrait_6_storage.data) },
    {selection_portrait_7_storage.data,  sizeof(selection_portrait_7_storage.data) },
    {selection_portrait_8_storage.data,  sizeof(selection_portrait_8_storage.data) },
    {selection_portrait_9_storage.data,  sizeof(selection_portrait_9_storage.data) },
    {selection_portrait_10_storage.data, sizeof(selection_portrait_10_storage.data)},
    {selection_portrait_11_storage.data, sizeof(selection_portrait_11_storage.data)},
    {selection_portrait_12_storage.data, sizeof(selection_portrait_12_storage.data)},
    {selection_portrait_13_storage.data, sizeof(selection_portrait_13_storage.data)},
    {selection_portrait_14_storage.data, sizeof(selection_portrait_14_storage.data)},
    {selection_portrait_15_storage.data, sizeof(selection_portrait_15_storage.data)},
    {selection_portrait_16_storage.data, sizeof(selection_portrait_16_storage.data)},
    {selection_portrait_17_storage.data, sizeof(selection_portrait_17_storage.data)},
    {selection_portrait_18_storage.data, sizeof(selection_portrait_18_storage.data)},
    {selection_portrait_19_storage.data, sizeof(selection_portrait_19_storage.data)},
    {selection_portrait_20_storage.data, sizeof(selection_portrait_20_storage.data)},
    {selection_portrait_21_storage.data, sizeof(selection_portrait_21_storage.data)},
};

const FRONTEND_RESOURCE score_tex_assets[3] = {
    {score_tex_0_storage.data, sizeof(score_tex_0_storage.data)},
    {score_tex_1_storage.data, sizeof(score_tex_1_storage.data)},
    {score_tex_2_storage.data, sizeof(score_tex_2_storage.data)},
};

const FRONTEND_RESOURCE force_hud_texs[3] = {
    {force_hud_tex_0_storage.data, sizeof(force_hud_tex_0_storage.data)},
    {force_hud_tex_1_storage.data, sizeof(force_hud_tex_1_storage.data)},
    {force_hud_tex_2_storage.data, sizeof(force_hud_tex_2_storage.data)},
};
