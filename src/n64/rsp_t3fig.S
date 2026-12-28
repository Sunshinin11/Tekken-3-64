#include <rsp_queue.inc>
#include <rdpq_macros.h>

# Tekken 3 N64 - lutadores com z-buffer. A CPU manda um comando por parte do corpo e um por textura; aqui o RSP pega cada poligono da
# lista pronta, descarta o que esta de costas, monta os vertices e manda os triangulos ao RDP.

    .data
    RSPQ_BeginOverlayHeader
        RSPQ_DefineCommand FIG_Cmd_Load,  16   # 0: a1 parte (1104 bytes: 110 xy, 110 z, 91 cores)  a2 deslocamento x | y  a3 z por unidade de ajuste
        RSPQ_DefineCommand FIG_Cmd_Group, 16   # 1: a0 quantos  a1 poligonos (32 bytes cada)  a2 comandos que prendem a textura  a3 bytes
        RSPQ_DefineCommand FIG_Cmd_End,   4    # 2
        RSPQ_DefineCommand FIG_Cmd_LoadS, 16   # 3: objeto do cenario: a0 vertices  a1 xy  a2 deslocamento. Sem z e sem descarte de costas; cor unica no poligono
    RSPQ_EndOverlayHeader

    RSPQ_BeginSavedState
FIG_OUT_OFF: .byte 0
    .align 1
FIG_K:      .half 0
FIG_CMD:    .half 0x0F00             # triangulo com cor, textura e z; sem z no cenario
    .align 4
FIG_S:      .ds.b 1104             # parte do corpo atual: o som pode entrar entre um comando e outro
FIG_XY:     .ds.b 16
    RSPQ_EndSavedState

    .align 4
FIG_HI:     .half 1280, 960, 1280, 960, 1280, 960, 1280, 960
FIG_VTX:
    .rept 4
    .word 0, 0x003F, 0, 0, 0x00010000, 0x00010000, 0, 0
    .endr

    .bss
    .align 4
FIG_OUT:    .ds.b 0xB0 * 2
FIG_REC:    .ds.b 256 + 16
#define S_Z   (472)
#define S_COL (712)

    .text
    .func FIG_Cmd_End
FIG_Cmd_End:
    sb zero, %lo(FIG_OUT_OFF)
    j RDPQ_Triangle_Send_End
    nop
    .endfunc

    .func FIG_Cmd_Load
FIG_Cmd_Load:
    sh a3, %lo(FIG_K)
    li t3, 0x0F00
    li s5, 55
    li t0, 1103
FIG_LoadGo:
    sh t3, %lo(FIG_CMD)
    move s0, a1
    jal DMAIn
    li s4, %lo(FIG_S)
    # as posicoes ja vem em quartos de pixel do N64, x | y; soma o deslocamento de tela, quando ha
    beqz a2, FIG_LoadDone
    sw a2, %lo(FIG_REC)
    li s1, %lo(FIG_REC)
    llv $v22.e0, 0,s1
    llv $v22.e2, 0,s1
    li s1, %lo(FIG_S)
    move t2, s5
1:  ldv $v01.e0, 0,s1
    addiu t2, t2, -1
    vaddc $v01, $v01, $v22
    sdv $v01.e0, 0,s1
    bgtz t2, 1b
    addiu s1, s1, 8
FIG_LoadDone:
    j RSPQ_Loop
    nop
    .endfunc

    .func FIG_Cmd_LoadS
FIG_Cmd_LoadS:
    andi t0, a0, 0x1FF
    addiu s5, t0, 1
    srl s5, s5, 1
    sll t0, t0, 2
    li t3, 0x0E00
    j FIG_LoadGo
    addiu t0, t0, -1
    .endfunc

    .func FIG_Cmd_Group
FIG_Cmd_Group:
    andi s5, a0, 0xFFF
    move s6, a1
    move s1, a3
    # textura: os comandos ja vem prontos
    move s0, a2
    li s4, %lo(FIG_REC)
    jal DMAIn
    addiu t0, s1, -1
1:  mfc0 t0, COP0_DMA_BUSY       # triangulo anterior: espera e avisa o RDP
    bnez t0, 1b
    sb zero, %lo(FIG_OUT_OFF)
    jal RSPQCmd_RdpAppendBuffer
    lw a0, %lo(RDPQ_CURRENT)
    addiu s3, s1, %lo(FIG_REC)
    jal RDPQ_Send
    li s4, %lo(FIG_REC)

FIG_Chunk:
    blez s5, FIG_Done
    li s1, 8
    slt t0, s5, s1
    beqz t0, 1f
    nop
    move s1, s5
1:  mfc0 t0, COP0_DMA_BUSY       # os comandos de textura saem do mesmo buffer
    bnez t0, 1b
    sll t0, s1, 5
    move s0, s6
    li s4, %lo(FIG_REC)
    jal DMAIn
    addiu t0, t0, -1
    sll t0, s1, 5
    addu s6, s6, t0
    subu s5, s5, s1
    li s0, %lo(FIG_REC)

FIG_Rec:
    lhu t7, %lo(FIG_CMD)
    andi t7, t7, 0x100
    beqz t7, FIG_Scene
    # de frente? sinal da area
    lbu t0, 0(s0)
    lbu t1, 1(s0)
    lbu t2, 28(s0)
    sll t0, t0, 2
    sll t1, t1, 2
    sll t2, t2, 2
    addiu t0, t0, %lo(FIG_S)
    addiu t1, t1, %lo(FIG_S)
    addiu t2, t2, %lo(FIG_S)
    llv $v01.e0, 0,t0
    llv $v02.e0, 0,t1
    llv $v03.e0, 0,t2
    vsubc $v02, $v02, $v01
    vsubc $v03, $v03, $v01
    vsubc $v04, vzero, $v03
    vmudh $v05, $v02, $v03.e1
    vmadh $v05, $v04, $v02.e1
    lhu t4, 24(s0)
    lh t6, 26(s0)
    mfc2 t3, $v05.e0
    bgtz t3, FIG_Front
    andi t5, t4, 2
    beqz t5, FIG_Next
    nop
    sub t6, zero, t6
FIG_Front:
    beqz t6, 2f
    li s2, 0
    lh t0, %lo(FIG_K)
    mtc2 t6, $v06.e0
    mtc2 t0, $v07.e0
    vmudn $v06, $v06, $v07
    mfc2 s2, $v06.e0
2:  # vertices
    andi t9, t4, 1
    addiu t9, t9, 3
    move t8, s0
    addiu t7, s0, 8              # ST
    li s4, %lo(FIG_VTX)
3:  lbu t0, 0(t8)
    lbu t1, 4(t8)
    lw t3, 0(t7)
    sll t2, t0, 2
    sll t0, t0, 1
    sll t1, t1, 2
    lw t2, %lo(FIG_S)(t2)
    lh t0, %lo(FIG_S) + S_Z(t0)
    lw t1, %lo(FIG_S) + S_COL(t1)
    sub t0, t0, s2
    sw t2, 0x00(s4)
    bgez t0, 4f
    sw t1, 0x08(s4)
    li t0, 0
4:  slti t2, t0, 0x7FFF
    bnez t2, 5f
    sw t3, 0x0C(s4)
    li t0, 0x7FFF
5:  sh t0, 0x04(s4)
    addiu t9, t9, -1
    addiu t8, t8, 1
    addiu t7, t7, 4
    bnez t9, 3b
    addiu s4, s4, 0x20

FIG_Draw:
    li a1, %lo(FIG_VTX)
    li a2, %lo(FIG_VTX) + 0x20
    jal FIG_Tri
    li a3, %lo(FIG_VTX) + 0x40
    lhu t4, 24(s0)
    andi t4, t4, 1
    beqz t4, FIG_Next
    li a1, %lo(FIG_VTX) + 0x20
    li a2, %lo(FIG_VTX) + 0x60
    jal FIG_Tri
    li a3, %lo(FIG_VTX) + 0x40
FIG_Next:
    addiu s1, s1, -1
    bnez s1, FIG_Rec
    addiu s0, s0, 32
    j FIG_Chunk
    nop
    # poligono do cenario: descarta o que esta todo fora da tela
FIG_Scene:
    lhu t4, 24(s0)
    li s4, %lo(FIG_VTX)
    lw t7, 4(s0)
    .set i, 0
    .rept 4
    lbu t0, i(s0)
    sll t0, t0, 2
    lw t0, %lo(FIG_S)(t0)
    lw t1, 8 + i * 4(s0)
    sw t0, 0x00 + i * 0x20(s4)
    sw t0, %lo(FIG_XY) + i * 4
    sw t7, 0x08 + i * 0x20(s4)
    sw t1, 0x0C + i * 0x20(s4)
    .set i, i + 1
    .endr
    li s2, %lo(FIG_XY)
    lqv $v01, 0,s2
    li s2, %lo(FIG_HI)
    lqv $v02, 0,s2
    vlt $v03, $v01, $v02
    cfc2 t0, COP2_CTRL_VCC
    vlt $v03, vzero, $v01
    andi t1, t0, 0x55
    beqz t1, FIG_Next
    andi t0, t0, 0xAA
    beqz t0, FIG_Next
    cfc2 t2, COP2_CTRL_VCC
    andi t1, t2, 0x55
    beqz t1, FIG_Next
    andi t2, t2, 0xAA
    bnez t2, FIG_Draw
    nop
    j FIG_Next
    nop
FIG_Done:
    j RSPQ_Loop
    nop
    .endfunc

    .func FIG_Tri
FIG_Tri:
    move s7, ra
    lbu t7, %lo(FIG_OUT_OFF)
    lhu a0, %lo(FIG_CMD)
    li v0, 2
    jal RDPQ_Triangle_Send_Async
    addiu s3, t7, %lo(FIG_OUT)
    lbu t7, %lo(FIG_OUT_OFF)
    xori t7, t7, 0xB0
    jr s7
    sb t7, %lo(FIG_OUT_OFF)
    .endfunc

RDPQ_Triangle_Cull:
RDPQ_Triangle_Clip:
    jr ra
    nop

#include <rsp_rdpq.inc>
