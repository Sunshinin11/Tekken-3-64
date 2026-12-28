#include <rsp_queue.inc>

# Tekken 3 N64 - vertices dos lutadores no RSP: projecao e luz, 8 por vez. Vem do rsp_d2vp do Driver 2 N64.
# Le os vertices como estao no disco (x, y, z, 0 de 16 bits, byte menor primeiro).
#   projecao: a = t + ((r . v) >> 12); prof = clamp(a3, 0, 0xffff); q = arredonda(H * 65536 / prof), ou 0x1ffff se H >= 2*prof
#             x = clamp(cx + ((clamp16(a1) * q) >> 16), -0x400, 0x3ff), y igual
#   luz:      l = clamp(L . n, 0, 0x7fff); c = clamp(C . l + fundo, 0, 0x7fff); cor = min((base * c) >> 12, 255)

    .data
    RSPQ_BeginOverlayHeader
        RSPQ_DefineCommand VP_Cmd_SetProj,  16  # 0
        RSPQ_DefineCommand VP_Cmd_Proj,     64  # 1
        RSPQ_DefineCommand VP_Cmd_SetLight, 52  # 2
        RSPQ_DefineCommand VP_Cmd_Light,    64  # 3
        RSPQ_DefineCommand VP_Cmd_PartV,    64  # 4
        RSPQ_DefineCommand VP_Cmd_PartL,    64  # 5
    RSPQ_EndOverlayHeader

    RSPQ_BeginSavedState
    .align 4
VP_PROJ:    .half 0, 0, 0, 0, 0, 0, 0, 0    # H, Hlim ^ 0x8000, cx, 0, cy, 0
VP_COLOR:   .ds.b 48                        # 3 linhas: fundo baixo, fundo alto*4, (r baixo, r alto) x 3
    # peca inteira do lutador (comandos 4 e 5): 110 posicoes, 110 z, 91 cores, com folga para a ultima leva de 8
    .align 4
#define PT_Z   472
#define PT_C   712
#define PT_LEN 1104
VP_PART:    .ds.b PT_LEN
VP_OUT:     .word 0
    # pontos divididos com as pecas vizinhas
VP_CS:      .ds.b 88 * 4
VP_CZ:      .ds.b 88 * 2
VP_CC:      .ds.b 48 * 4
    .align 4
VP_PRG:     .ds.b 512
    .align 4
    RSPQ_EndSavedState

    .align 4
VP_CONST:
    .half 1, 1, 1, 1, 1, 1, 1, 1
    .half 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000
    .half 0x4000, 0x4000, 0x4000, 0x4000, 0x4000, 0x4000, 0x4000, 0x4000
    .half 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF
    .half 0xFC00, 0x03FF, 0x00FF, 0x7FFF, 56988, 0, 0, 0
    .half 1, 2, 4, 8, 16, 32, 64, 128
    .half 256, 512, 1024, 2048, 4096, 8192, 16384, 32768

    .bss
    .align 4
VP_IN:      .ds.b 64 * 8 + 16
    .align 4
VP_SCR:     .ds.b 64 * 4
VP_DEP:     .ds.b 64 * 2

#define vONE   $v01
#define vK8000 $v02
#define vK4000 $v03
#define vKFFFF $v04
#define vKLIM  $v05
#define vPOWL  $v06
#define vPOWH  $v07
#define vP     $v08
#define vR0    $v09
#define vR1    $v10
#define vR2    $v11
#define vX     $v12
#define vY     $v13
#define vZ     $v14
#define vIR1   $v15
#define vIR2   $v16
#define vA3H   $v17
#define vA3M   $v18
#define vS     $v19
#define vSx    $v20
#define vRem   $v21
#define vQ     $v22
#define vQi    $v23
#define vD     $v24
#define vDx    $v25
#define vRx    $v26
#define vA     $v27
#define vB     $v28
#define vT     $v29
#define vSX    $v30
#define vSY    $v31
# na luz
#define vC0    $v15
#define vC1    $v16
#define vC2    $v17
#define vL0    $v18
#define vL1    $v19
#define vL2    $v20
#define vBase  $v21

    .text
    .func VP_Cmd_SetProj
VP_Cmd_SetProj:
    sw a1, %lo(VP_PROJ) + 0
    sw a2, %lo(VP_PROJ) + 4
    jr ra
    sw a3, %lo(VP_PROJ) + 8
    .endfunc

    .func VP_Cmd_SetLight
VP_Cmd_SetLight:
    addiu s1, rspq_dmem_buf_ptr, %lo(RSPQ_DMEM_BUFFER) - 48
    li s2, %lo(VP_COLOR)
    li t1, 12
1:  lw t0, 0(s1)
    addiu s1, s1, 4
    sw t0, 0(s2)
    addiu t1, t1, -1
    bnez t1, 1b
    addiu s2, s2, 4
    jr ra
    nop
    .endfunc

    # um passo da divisao: rem < d sempre; bit = (2*rem >= d)
    .macro DIVSTEP pow
    vsubc vD, vS, vRem
    vxor vDx, vD, vK8000
    vxor vRx, vRem, vK8000
    vadd vT, vzero, vzero
    vlt vT, vRx, vDx
    vsubc vA, vRem, vD
    vaddc vB, vRem, vRem
    vmrg vRem, vB, vA
    vmrg vT, vzero, \pow
    vor vQ, vQ, vT
    .endm

    # comum: constantes e parametros (a0 quantos, a1 origem, a2 destino, a3 outro)
    .func VP_Setup
VP_Setup:
    li s1, %lo(VP_CONST)
    lqv vONE,  0x00,s1
    lqv vK8000,0x10,s1
    lqv vK4000,0x20,s1
    lqv vKFFFF,0x30,s1
    lqv vKLIM, 0x40,s1
    lqv vPOWL, 0x50,s1
    lqv vPOWH, 0x60,s1
    li s1, %lo(VP_PROJ)
    lqv vP, 0,s1
    andi s5, a0, 0x1FF
    move s6, a1
    move s7, a2
    addiu s1, rspq_dmem_buf_ptr, %lo(RSPQ_DMEM_BUFFER) - 48
    llv vR0.e0, 0,s1
    llv vR0.e2, 4,s1
    llv vR0.e4, 8,s1
    llv vR0.e6, 12,s1
    llv vR1.e0, 16,s1
    llv vR1.e2, 20,s1
    llv vR1.e4, 24,s1
    llv vR1.e6, 28,s1
    llv vR2.e0, 32,s1
    llv vR2.e2, 36,s1
    llv vR2.e4, 40,s1
    llv vR2.e6, 44,s1
    jr ra
    move t8, a3
    .endfunc

    # traz ate 64 vertices: s3 = quantos, s2 = onde
    .func VP_Fetch
VP_Fetch:
    move t9, ra
    move s3, s5
    slti t0, s3, 65
    bnez t0, 1f
    nop
    li s3, 64
1:  move s0, s6
    li s4, %lo(VP_IN)
    sll t0, s3, 3
    jal DMAIn
    addiu t0, t0, 7
    move s2, s4
    andi t0, a0, 0x8000                 # peca: continua gravando em VP_PART
    bnez t0, JrT9
    move t3, s3
    li s1, %lo(VP_SCR)
    jr t9
    li t4, %lo(VP_DEP)
JrT9:
    jr t9
    nop
    .endfunc

    .func VP_Load
VP_Load:
    lsv vX.e0, 0,s2
    lsv vY.e0, 2,s2
    lsv vZ.e0, 4,s2
    lsv vX.e1, 8,s2
    lsv vY.e1, 10,s2
    lsv vZ.e1, 12,s2
    lsv vX.e2, 16,s2
    lsv vY.e2, 18,s2
    lsv vZ.e2, 20,s2
    lsv vX.e3, 24,s2
    lsv vY.e3, 26,s2
    lsv vZ.e3, 28,s2
    lsv vX.e4, 32,s2
    lsv vY.e4, 34,s2
    lsv vZ.e4, 36,s2
    lsv vX.e5, 40,s2
    lsv vY.e5, 42,s2
    lsv vZ.e5, 44,s2
    lsv vX.e6, 48,s2
    lsv vY.e6, 50,s2
    lsv vZ.e6, 52,s2
    lsv vX.e7, 56,s2
    lsv vY.e7, 58,s2
    lsv vZ.e7, 60,s2
#define vK256 vPOWH.e0
    # do disco vem com o byte menor primeiro
    vmudl vA, vX, vK256
    vmudn vX, vX, vK256
    vmudl vB, vY, vK256
    vor vX, vX, vA
    vmudn vY, vY, vK256
    vmudl vA, vZ, vK256
    vor vY, vY, vB
    vmudn vZ, vZ, vK256
    vor vZ, vZ, vA
    jr ra
    nop
    .endfunc

    #############################################################
    # a0: n  a1: vertices  a2: tela (palavras y<<16 | x)  a3: profundidades >> 5 (16 bits); 3 linhas de 8 meias-palavras
    #############################################################
    .func VP_Cmd_Proj
VP_Cmd_Proj:
    li fp, %lo(RSPQ_Loop)
    jal VP_Setup
    nop
VP_Chunk:
    blez s5, VP_Done
    nop
    jal VP_Fetch
    nop
VP_Group:
    jal VP_Load
    nop
    vmudh vT, vONE, vR0.e0
    vmadh vT, vK4000, vR0.e1
    vmadm vT, vX, vR0.e2
    vmadh vT, vX, vR0.e3
    vmadm vT, vY, vR0.e4
    vmadh vT, vY, vR0.e5
    vmadm vT, vZ, vR0.e6
    vmadh vIR1, vZ, vR0.e7
    vmudh vT, vONE, vR1.e0
    vmadh vT, vK4000, vR1.e1
    vmadm vT, vX, vR1.e2
    vmadh vT, vX, vR1.e3
    vmadm vT, vY, vR1.e4
    vmadh vT, vY, vR1.e5
    vmadm vT, vZ, vR1.e6
    vmadh vIR2, vZ, vR1.e7
    vmudh vT, vONE, vR2.e0
    vmadh vT, vK4000, vR2.e1
    vmadm vT, vX, vR2.e2
    vmadh vT, vX, vR2.e3
    vmadm vT, vY, vR2.e4
    vmadh vT, vY, vR2.e5
    vmadm vT, vZ, vR2.e6
    vmadh vT, vZ, vR2.e7
    vsar vA3H, COP2_ACC_HI
    vsar vA3M, COP2_ACC_MD
    vadd vT, vzero, vzero
    vlt vT, vA3H, vzero                 # a3 < 0
    vmrg vS, vzero, vA3M
    vadd vT, vzero, vzero
    vlt vT, vzero, vA3H                 # a3 > 0xffff
    vmrg vS, vKFFFF, vS
    vxor vSx, vS, vK8000
    vadd vT, vzero, vzero
    vlt vT, vSx, vP.e1                  # prof < Hlim: q = 0x1ffff
    cfc2 t7, COP2_CTRL_VCC
    vor vRem, vzero, vP.e0
    vxor vRx, vRem, vK8000
    vadd vT, vzero, vzero
    vlt vT, vRx, vSx
    vsubc vA, vRem, vS
    vmrg vRem, vRem, vA
    vmrg vQi, vzero, vONE
    vxor vQ, vQ, vQ
    DIVSTEP vPOWH.e7
    DIVSTEP vPOWH.e6
    DIVSTEP vPOWH.e5
    DIVSTEP vPOWH.e4
    DIVSTEP vPOWH.e3
    DIVSTEP vPOWH.e2
    DIVSTEP vPOWH.e1
    DIVSTEP vPOWH.e0
    DIVSTEP vPOWL.e7
    DIVSTEP vPOWL.e6
    DIVSTEP vPOWL.e5
    DIVSTEP vPOWL.e4
    DIVSTEP vPOWL.e3
    DIVSTEP vPOWL.e2
    DIVSTEP vPOWL.e1
    DIVSTEP vPOWL.e0
    # arredonda: mais um se 2*resto >= prof
    vsubc vD, vS, vRem
    vxor vDx, vD, vK8000
    vxor vRx, vRem, vK8000
    vadd vT, vzero, vzero
    vlt vT, vRx, vDx
    vmrg vT, vzero, vONE
    vaddc vQ, vQ, vT
    vadd vQi, vQi, vzero
    ctc2 t7, COP2_CTRL_VCC
    vmrg vQ, vKFFFF, vQ
    vmrg vQi, vONE, vQi
    vmudh vT, vONE, vP.e2
    vmadm vT, vIR1, vQ
    vmadh vSX, vIR1, vQi
    vmudh vT, vONE, vP.e4
    vmadm vT, vIR2, vQ
    vmadh vSY, vIR2, vQi
    vlt vSX, vSX, vKLIM.e1
    vge vSX, vSX, vKLIM.e0
    vlt vSY, vSY, vKLIM.e1
    vge vSY, vSY, vKLIM.e0
    vmudl vA, vS, vPOWH.e3              # prof >> 5
    andi t0, a0, 0x8000                 # lutadores: z linear na tela, 0x7fff - (q >> 2)
    beqz t0, 1f
    vmudl vB, vQ, vPOWH.e6
    vmudn vT, vQi, vK4000
    vor vB, vB, vT
    vxor vA, vB, vKLIM.e3
    # lutadores e cenario: ja em quartos de pixel do N64 (320/368 e 1/2), x | y
1:  andi t0, a0, 0xC000
    beqz t0, 1f
    nop
    vmudn vB, vSX, vPOWL.e2
    vmudn vT, vSY, vPOWL.e1
    vmudm vSY, vB, vKLIM.e4
    vor vSX, vzero, vT
1:
    ssv vSY.e0, 0,s1
    ssv vSX.e0, 2,s1
    ssv vSY.e1, 4,s1
    ssv vSX.e1, 6,s1
    ssv vSY.e2, 8,s1
    ssv vSX.e2, 10,s1
    ssv vSY.e3, 12,s1
    ssv vSX.e3, 14,s1
    ssv vSY.e4, 16,s1
    ssv vSX.e4, 18,s1
    ssv vSY.e5, 20,s1
    ssv vSX.e5, 22,s1
    ssv vSY.e6, 24,s1
    ssv vSX.e6, 26,s1
    ssv vSY.e7, 28,s1
    ssv vSX.e7, 30,s1
    ssv vA.e0, 0,t4
    ssv vA.e1, 2,t4
    ssv vA.e2, 4,t4
    ssv vA.e3, 6,t4
    ssv vA.e4, 8,t4
    ssv vA.e5, 10,t4
    ssv vA.e6, 12,t4
    ssv vA.e7, 14,t4
    addiu t4, t4, 16
    addiu s2, s2, 0x40
    addiu t3, t3, -8
    bgtz t3, VP_Group
    addiu s1, s1, 0x20
    # devolve
    andi t0, a0, 0x8000
    bnez t0, VP_NextV
    move s0, t8
    li s4, %lo(VP_DEP)
    sll t0, s3, 1
    jal DMAOut
    addiu t0, t0, -1
    sll t0, s3, 1
    addu t8, t8, t0
    jal VP_SendScr
    nop
    j VP_Chunk
    nop
VP_NextV:
    sll t0, s3, 3
    addu s6, s6, t0
    j VP_Chunk
    subu s5, s5, s3
    .endfunc

    .func VP_SendScr
VP_SendScr:
    move t9, ra
    move s0, s7
    li s4, %lo(VP_SCR)
    sll t0, s3, 2
    jal DMAOut
    addiu t0, t0, -1
    sll t0, s3, 3
    addu s6, s6, t0
    sll t0, s3, 2
    addu s7, s7, t0
    jr t9
    subu s5, s5, s3
    .endfunc

VP_Done:
    jr fp
    nop

    #############################################################
    # a0: n  a1: normais  a2: cores  a3: codigo<<24 | b<<16 | g<<8 | r; 3 linhas como as da projecao (sem translacao)
    #############################################################
    .func VP_Cmd_Light
VP_Cmd_Light:
    li fp, %lo(RSPQ_Loop)
VP_LightGo:
    jal VP_Setup
    nop
    li s1, %lo(VP_COLOR)
    lqv vC0, 0,s1
    lqv vC1, 16,s1
    lqv vC2, 32,s1
    andi t0, a0, 0x8000                 # lutadores: cor em dobro (128 = 1,0) e ja em R G B 255
    srl t0, t0, 15
    addiu t2, t0, 4
    andi t0, t8, 0xFF
    sllv t0, t0, t2
    mtc2 t0, vBase.e0
    srl t0, t8, 8
    andi t0, t0, 0xFF
    sllv t0, t0, t2
    mtc2 t0, vBase.e1
    srl t0, t8, 16
    andi t0, t0, 0xFF
    sllv t0, t0, t2
    mtc2 t0, vBase.e2
    srl t0, t8, 16
    andi t0, t0, 0xFF00
    mtc2 t0, vBase.e3
    andi t0, a0, 0x8000
    bnez t0, VP_LightPart
    nop
VP_LChunk:
    blez s5, VP_Done
    nop
    jal VP_Fetch
    nop
VP_LGroup:
    jal VP_Load
    nop
    vmudm vT, vX, vR0.e2
    vmadh vT, vX, vR0.e3
    vmadm vT, vY, vR0.e4
    vmadh vT, vY, vR0.e5
    vmadm vT, vZ, vR0.e6
    vmadh vL0, vZ, vR0.e7
    vge vL0, vL0, vzero
    vmudm vT, vX, vR1.e2
    vmadh vT, vX, vR1.e3
    vmadm vT, vY, vR1.e4
    vmadh vT, vY, vR1.e5
    vmadm vT, vZ, vR1.e6
    vmadh vL1, vZ, vR1.e7
    vge vL1, vL1, vzero
    vmudm vT, vX, vR2.e2
    vmadh vT, vX, vR2.e3
    vmadm vT, vY, vR2.e4
    vmadh vT, vY, vR2.e5
    vmadm vT, vZ, vR2.e6
    vmadh vL2, vZ, vR2.e7
    vge vL2, vL2, vzero
    vmudh vT, vONE, vC0.e0
    vmadh vT, vK4000, vC0.e1
    vmadm vT, vL0, vC0.e2
    vmadh vT, vL0, vC0.e3
    vmadm vT, vL1, vC0.e4
    vmadh vT, vL1, vC0.e5
    vmadm vT, vL2, vC0.e6
    vmadh vX, vL2, vC0.e7
    vmudh vT, vONE, vC1.e0
    vmadh vT, vK4000, vC1.e1
    vmadm vT, vL0, vC1.e2
    vmadh vT, vL0, vC1.e3
    vmadm vT, vL1, vC1.e4
    vmadh vT, vL1, vC1.e5
    vmadm vT, vL2, vC1.e6
    vmadh vY, vL2, vC1.e7
    vmudh vT, vONE, vC2.e0
    vmadh vT, vK4000, vC2.e1
    vmadm vT, vL0, vC2.e2
    vmadh vT, vL0, vC2.e3
    vmadm vT, vL1, vC2.e4
    vmadh vT, vL1, vC2.e5
    vmadm vT, vL2, vC2.e6
    vmadh vZ, vL2, vC2.e7
    vge vX, vX, vzero
    vge vY, vY, vzero
    vge vZ, vZ, vzero
    vmudl vX, vX, vBase.e0
    vmudl vY, vY, vBase.e1
    vmudl vZ, vZ, vBase.e2
    vlt vX, vX, vKLIM.e2
    vlt vY, vY, vKLIM.e2
    vlt vZ, vZ, vKLIM.e2
    andi t0, a0, 0x8000
    beqz t0, 1f
    nop
    vmudn vX, vX, vPOWH.e0              # R G | B FF
    vmudn vA, vZ, vPOWH.e0
    vor vZ, vX, vY
    b 2f
    vor vX, vA, vKLIM.e2
1:  vmudn vY, vY, vPOWH.e0
    vor vZ, vZ, vBase.e3
    vor vX, vX, vY
2:
    ssv vZ.e0, 0,s1
    ssv vX.e0, 2,s1
    ssv vZ.e1, 4,s1
    ssv vX.e1, 6,s1
    ssv vZ.e2, 8,s1
    ssv vX.e2, 10,s1
    ssv vZ.e3, 12,s1
    ssv vX.e3, 14,s1
    ssv vZ.e4, 16,s1
    ssv vX.e4, 18,s1
    ssv vZ.e5, 20,s1
    ssv vX.e5, 22,s1
    ssv vZ.e6, 24,s1
    ssv vX.e6, 26,s1
    ssv vZ.e7, 28,s1
    ssv vX.e7, 30,s1
    addiu s2, s2, 0x40
    addiu t3, t3, -8
    bgtz t3, VP_LGroup
    addiu s1, s1, 0x20
    andi t0, a0, 0x8000
    bnez t0, 1f
    sll t0, s3, 3
    jal VP_SendScr
    nop
    j VP_LChunk
    nop
1:  addu s6, s6, t0
    j VP_LChunk
    subu s5, s5, s3
    .endfunc

    #############################################################
    # Peca do lutador, 1a metade. a0: n | 0x8000 | (tamanho do roteiro / 8) << 16   a1: roteiro   a2: destino   a3: vertices; 3 linhas
    # Roteiro (fig.inc): meias-palavras [0] copias da propria peca  [1] copias das vizinhas  [2] contas  [3] onde comecam as contas
    #   [4] cores da propria  [5] cores das vizinhas  [6] inicio  [7] cores para as vizinhas  [8] cores para a propria  [9] onde comecam as listas de cor
    #   contas a partir do byte 20: bits 0-7 indice, 0x100 metade, 0x200 soma o outro, 0x400 o outro e das vizinhas, 0x800 grava no outro
    #############################################################
    .func VP_Cmd_PartV
VP_Cmd_PartV:
    move s0, a1
    li s4, %lo(VP_PRG)
    srl t0, a0, 16
    andi t0, t0, 0xFF
    sll t0, t0, 3
    jal DMAIn
    addiu t0, t0, -1
    sw a2, %lo(VP_OUT)
    jal VP_Setup
    move a1, a3
    li s1, %lo(VP_PART)
    li t4, %lo(VP_PART) + PT_Z
    lhu t6, %lo(VP_PRG) + 4
    sll t6, t6, 1
    addiu t5, t6, %lo(VP_PRG) + 20
    lhu t6, %lo(VP_PRG) + 0
    li t7, %lo(VP_PART)
    jal VP_Copy
    li t8, %lo(VP_PART) + PT_Z
    lhu t6, %lo(VP_PRG) + 2
    li t7, %lo(VP_CS)
    jal VP_Copy
    li t8, %lo(VP_CZ)
    # a ultima leva grava ate 7 pontos a mais; o que ja estava ali ainda serve a peca seguinte
    sll t0, s5, 2
    addu s2, s1, t0
    sll t0, s5, 1
    addu t6, t4, t0
    sh s2, %lo(VP_SCR) + 48
    sh t6, %lo(VP_SCR) + 50
    li t7, %lo(VP_SCR)
    jal VP_Keep
    nop
    j VP_Chunk
    li fp, %lo(VP_PostV)
    .endfunc

    # copia t6 pontos (indices em t5) de t7/t8 para s1/t4
    .func VP_Copy
VP_Copy:
    beqz t6, JrRa
1:  lbu t0, 0(t5)
    addiu t5, t5, 1
    sll t1, t0, 2
    addu t1, t1, t7
    sll t0, t0, 1
    addu t0, t0, t8
    lw t1, 0(t1)
    lhu t0, 0(t0)
    addiu t6, t6, -1
    sw t1, 0(s1)
    addiu s1, s1, 4
    sh t0, 0(t4)
    bnez t6, 1b
    addiu t4, t4, 2
    jr ra
    nop
    .endfunc

    # guarda 8 pontos de s2/t6 em t7
    .func VP_Keep
VP_Keep:
    ldv vX.e0, 0,s2
    ldv vX.e4, 8,s2
    ldv vY.e0, 16,s2
    ldv vY.e4, 24,s2
    ldv vZ.e0, 0,t6
    ldv vZ.e4, 8,t6
    sqv vX, 0,t7
    sqv vY, 16,t7
    jr ra
    sqv vZ, 32,t7
    .endfunc

    .func VP_Post
VP_PostV:
    li t7, %lo(VP_SCR)
    lhu s2, 48(t7)
    lhu t6, 50(t7)
    lqv vX, 0,t7
    lqv vY, 16,t7
    lqv vZ, 32,t7
    sdv vX.e0, 0,s2
    sdv vX.e4, 8,s2
    sdv vY.e0, 16,s2
    sdv vY.e4, 24,s2
    sdv vZ.e0, 0,t6
    sdv vZ.e4, 8,t6
VP_Post:
    lhu t6, %lo(VP_PRG) + 4
    beqz t6, 6f
    lhu t0, %lo(VP_PRG) + 6
    li t5, %lo(VP_PRG) + 20
    sll s1, t0, 2
    sll t4, t0, 1
    addiu s1, s1, %lo(VP_PART)
    addiu t4, t4, %lo(VP_PART) + PT_Z
1:  lhu t0, 0(t5)
    llv vX.e0, 0,s1
    lsv vX.e2, 0,t4
    andi t1, t0, 0xFF
    sll t2, t1, 2
    sll t1, t1, 1
    andi t3, t0, 0x400
    beqz t3, 2f
    addiu t5, t5, 2
    addiu t2, t2, VP_CS - VP_PART
    addiu t1, t1, VP_CZ - VP_PART - PT_Z
2:  addiu t2, t2, %lo(VP_PART)
    addiu t1, t1, %lo(VP_PART) + PT_Z
    andi t3, t0, 0x100
    beqz t3, 3f
    andi t3, t0, 0x200
    vmudm vX, vX, vK8000
3:  beqz t3, 4f
    andi t3, t0, 0x800
    llv vY.e0, 0,t2
    lsv vY.e2, 0,t1
    vaddc vX, vX, vY
4:  beqz t3, 5f
    addiu t6, t6, -1
    slv vX.e0, 0,t2
    ssv vX.e2, 0,t1
5:  slv vX.e0, 0,s1
    ssv vX.e2, 0,t4
    addiu s1, s1, 4
    bnez t6, 1b
    addiu t4, t4, 2
6:  j RSPQ_Loop
    nop
    .endfunc

    #############################################################
    # 2a metade: cores e entrega. a0: n | 0x8000   a1: normais   a3: cor da luz; 3 linhas
    #############################################################
    .func VP_Cmd_PartL
VP_Cmd_PartL:
    j VP_LightGo
    li fp, %lo(VP_PostL)
VP_LightPart:
    lhu t5, %lo(VP_PRG) + 18
    li s1, %lo(VP_PART) + PT_C
    addiu t5, t5, %lo(VP_PRG)
    lhu t6, %lo(VP_PRG) + 8
    jal VP_CopyC
    li t7, %lo(VP_PART) + PT_C
    lhu t6, %lo(VP_PRG) + 10
    jal VP_CopyC
    li t7, %lo(VP_CC)
    j VP_LChunk
    sh t5, %lo(VP_PRG) + 18
    .endfunc

    .func VP_CopyC
VP_CopyC:
    beqz t6, JrRa
1:  lbu t0, 0(t5)
    addiu t5, t5, 1
    sll t0, t0, 2
    addu t0, t0, t7
    lw t0, 0(t0)
    addiu t6, t6, -1
    sw t0, 0(s1)
    bnez t6, 1b
    addiu s1, s1, 4
    jr ra
    nop
    .endfunc

    .func VP_PostL
VP_PostL:
    lhu t5, %lo(VP_PRG) + 18
    lhu t0, %lo(VP_PRG) + 12
    sll t0, t0, 2
    addiu s1, t0, %lo(VP_PART) + PT_C
    lhu t6, %lo(VP_PRG) + 14
    jal VP_SpreadC
    li t7, %lo(VP_CC)
    lhu t6, %lo(VP_PRG) + 16
    jal VP_SpreadC
    li t7, %lo(VP_PART) + PT_C
    lw s0, %lo(VP_OUT)
    li s4, %lo(VP_PART)
    jal DMAOut
    li t0, PT_LEN - 1
    j RSPQ_Loop
    nop
    .endfunc

    .func VP_SpreadC
VP_SpreadC:
    beqz t6, JrRa
1:  lbu t0, 0(t5)
    addiu t5, t5, 1
    sll t0, t0, 2
    addu t0, t0, t7
    lw t1, 0(s1)
    addiu t6, t6, -1
    addiu s1, s1, 4
    bnez t6, 1b
    sw t1, 0(t0)
    jr ra
    nop
    .endfunc
