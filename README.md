# Tekken 3 para Nintendo 64

> 🚧 **WIP (Work in Progress):** projeto em desenvolvimento.

![Versão](https://img.shields.io/badge/vers%C3%A3o-1.0.2-c8102e) ![Plataforma](https://img.shields.io/badge/plataforma-Nintendo%2064-2b2b2b) ![SDK](https://img.shields.io/badge/SDK-libdragon-e03c31) ![Expansion Pak](https://img.shields.io/badge/Expansion%20Pak-necess%C3%A1rio-b8860b) ![Jogadores](https://img.shields.io/badge/jogadores-1%20ou%202-1f6feb) ![ROM](https://img.shields.io/badge/ROM-n%C3%A3o%20inclusa-52525b)

🇧🇷 Português | [🇺🇸 English](#english)

Port nativo do **Tekken 3** de PlayStation para o Nintendo 64. A lógica do jogo, em C, roda direto no processador do console; o RSP projeta e ilumina os lutadores, o RDP desenha e o som sai pelo mixer da libdragon.

> Este repositório não contém a ROM nem os arquivos do jogo. Para compilar, você precisa do seu próprio disco (EUA, `SLUS-00402`).

![Luta](docs/media/luta.png)

| | |
|---|---|
| ![Título](docs/media/titulo.png) | ![Escolha do lutador](docs/media/escolha.png) |
| ![Versus](docs/media/versus.png) | ![Apresentação](docs/media/apresentacao.png) |
| ![Tekken Force](docs/media/force.png) | ![Tekken Ball](docs/media/ball.png) |
| ![Theater](docs/media/theater.png) | ![Memory Card](docs/media/memory_card.png) |

## Novidades da 1.0.2

- **Gerador de ROM para Windows:** com o seu disco na pasta, um clique monta a ROM, sem instalar nada. O jogo é o mesmo da 1.0.1.

## Novidades da 1.0.1

- **A escolha de personagem não trava mais no console.** A faixa dos lutadores usava um modo de cópia do RDP que travava o N64 real; os emuladores não mostravam.
- **As lutas começam sem engasgo.** Antes, cerca de meio segundo depois de a luta aparecer ainda saía aos trancos.
- **Carregamento mais curto** antes da luta: de 3,2 s para 2,6 s no caso medido, no ares-64.
- Se algo der errado, a tela de erro agora abre mesmo sem memória livre e mostra a causa.

## O que tem no port

- **Todos os modos:** Arcade, VS, Team Battle, Time Attack, Survival, Practice, Tekken Force, Tekken Ball e Theater. Os dois últimos são liberados jogando, como no original.
- **Meta de 60 quadros por segundo, com a lógica original de 60 passos por segundo.** Quando a imagem cai, o jogo não fica lento.
- **Gravação no Controller Pak**, o memory card do N64: personagens liberados, recordes e opções, com save automático opcional. Ocupa 2 páginas e aparece como `TEKKEN 3`. Nada fica no cartucho.
- **Filmes** em H.264: a abertura e os finais. Start pula.
- **Som nativo:** 399 efeitos e vozes em VADPCM e as músicas em ULC, tocados pelo RSP.
- Dois jogadores.

## Desempenho

Média de quadros por segundo com golpes sorteados, no emulador ares-64:

| Modo | Média |
|---|---|
| Lutas do Arcade | 57 |
| Tekken Ball | 36 |
| Tekken Force | 28 |

Nas lutas há quedas, em geral com efeitos na tela ou lutadores pesados, como Heihachi e Ogre. **São números de emulador:** o ares-64 não simula o tempo do chip gráfico, e o FPS ainda não foi medido em um N64 real.

## Controles

| Botão | Ação |
|---|---|
| Direcional ou analógico | Andar, pular e abaixar |
| B | Soco esquerdo (□) |
| C cima ou C esquerda | Soco direito (△) |
| A | Chute esquerdo (✕) |
| C direita ou C baixo | Chute direito (○) |
| L e R | L1 e R1 |
| Start | Pausar |

Os botões podem ser trocados em Option Mode > Key Configuration.

## Gerar a ROM no Windows, com um clique

1. Baixe `Tekken-3-64-ROM-Builder-Windows.zip` na [página de releases](https://github.com/Sunshinin11/Tekken-3-64/releases) e extraia tudo em uma pasta.
2. Coloque nela os arquivos `.bin` e `.cue` do seu disco (EUA, `SLUS-00402`), com as faixas separadas ou em um `.bin` só.
3. Clique em **BUILD ROM.bat**. Em alguns minutos aparece `Tekken 3 64.z64` na mesma pasta.

Windows de 64 bits e 2 GB livres. Não precisa instalar nada. O pacote não contém a ROM nem arquivos do jogo: os gráficos, sons e filmes saem do seu disco na hora.

## Como compilar

Linux ou WSL2, com `python3` e `numpy`, `ffmpeg` (com libx264), `gcc`, `make` e a [libdragon](https://github.com/DragonMinded/libdragon) (branch `preview`, commit `39d0d609`). O disco em `.bin` e `.cue`, com as faixas separadas: a faixa 1 tem o jogo e a faixa 2, uma música.

```bash
git clone https://github.com/Sunshinin11/Tekken-3-64.git
cd Tekken-3-64
# uma vez, na pasta da libdragon: git apply tools/libdragon.patch && make install && make tools-install
export N64_INST=/opt/libdragon
python3 tools/extract_disc.py "Tekken 3 (USA) (Track 1).bin" "Tekken 3 (USA) (Track 2).bin"
python3 tools/build_media.py      # alguns minutos
make -j
```

A ROM sai em `tekken3_64.z64`, com 64 MB. SHA-1 das faixas usadas: `68f32a8657376cb4d4504c160fd5e8ae4a4f18d6` e `ba8cbc6a371250a92b3d12c1154f489bd6b4b70b`.

| Pasta | Conteúdo |
|---|---|
| `src/game` | lógica do jogo |
| `src/n64` | o port: desenho, microcódigos do RSP, som, filmes, save e sistema |
| `src/psx` | só cabeçalhos: tipos e nomes que a lógica usa |
| `tools` | extração do disco e conversão para os formatos do N64 |
| `tools/windows` | gerador de ROM para Windows (`faz_pacote.sh` monta o ZIP) |

## O que ainda vem do PS1

Não há emulação de CPU, GPU, GTE, SPU ou memory card. Mas o código ainda guarda partes do formato original:

- a interface, os efeitos e o chão chegam ao desenho como uma lista de primitivas no formato do PS1, lida pelo código que fala com o RDP;
- as texturas ficam organizadas em páginas, em uma área de 1024 x 512, como na memória de vídeo do PS1;
- as contas 3D da lógica usam a mesma precisão do original, para os golpes baterem igual;
- algumas funções de sistema mantêm o nome da biblioteca do PS1, reescritas para o N64 ou vazias.

## Limitações

- Exige o Expansion Pak.
- Sem vibração: o Controller Pak ocupa o encaixe do Rumble Pak.
- O som não tem o eco do PS1.
- No emulador ares-64, os filmes aparecem com listras verticais. É do emulador.

## Créditos

Port de N64: [Sunshinin11](https://github.com/Sunshinin11). Base: a decompilação [psxports/Tekken3-xport](https://github.com/psxports/Tekken3-xport) e a biblioteca [psxports/xport](https://github.com/psxports/xport), ambas sob licença MIT ([src/game/LICENSE](src/game/LICENSE), [src/psx/LICENSE](src/psx/LICENSE)). Logo de abertura: veja [assets/intro](assets/intro/README.md). Projeto educacional e sem fins lucrativos; Tekken pertence à Bandai Namco.

---

<a id="english"></a>

# Tekken 3 for Nintendo 64

> 🚧 **WIP (Work in Progress):** this project is still in development.

Native Nintendo 64 port of the PlayStation version of **Tekken 3**. The game logic, in C, runs directly on the console's CPU; the RSP projects and lights the fighters, the RDP draws them and libdragon's mixer plays the sound.

> This repository contains neither the ROM nor any game files. To build it you need your own disc (USA, `SLUS-00402`).

## What is new in 1.0.2

- **ROM builder for Windows:** with your disc in the folder, one click builds the ROM, with nothing to install. The game is the same as 1.0.1.

## What is new in 1.0.1

- **Character select no longer hangs on the console.** The fighter strip used an RDP copy mode that locked up a real N64; emulators did not show it.
- **Fights start without a hitch.** For about half a second after the fight appeared, the picture used to stutter.
- **Shorter loading** before a fight: from 3.2 s to 2.6 s in the case measured, on ares-64.
- If something goes wrong, the error screen now opens even with no free memory and shows the cause.

## What's in the port

- **Every mode:** Arcade, VS, Team Battle, Time Attack, Survival, Practice, Tekken Force, Tekken Ball and Theater. The last two are unlocked by playing, as in the original.
- **Aims at 60 frames per second, with the original 60 logic steps per second.** When the frame rate drops, the game does not slow down.
- **Controller Pak saves:** unlocked characters, records and options, with optional auto save. It takes 2 pages and shows up as `TEKKEN 3`. Nothing is stored on the cartridge.
- **Movies** in H.264: the opening and the endings. Start skips them.
- **Native sound:** 399 effects and voices in VADPCM and the music in ULC, played by the RSP.
- Two players.

## Performance

Average frames per second with randomized moves, in the ares-64 emulator:

| Mode | Average |
|---|---|
| Arcade fights | 57 |
| Tekken Ball | 36 |
| Tekken Force | 28 |

Fights do drop at times, usually with effects on screen or heavy fighters such as Heihachi and Ogre. **These are emulator figures:** ares-64 does not model graphics chip timing, and FPS has not been measured on a real N64 yet.

## Controls

| Button | Action |
|---|---|
| D-pad or stick | Move, jump and crouch |
| B | Left punch (□) |
| C-up or C-left | Right punch (△) |
| A | Left kick (✕) |
| C-right or C-down | Right kick (○) |
| L and R | L1 and R1 |
| Start | Pause |

Buttons can be changed in Option Mode > Key Configuration.

## Build the ROM on Windows with one click

1. Download `Tekken-3-64-ROM-Builder-Windows.zip` from the [releases page](https://github.com/Sunshinin11/Tekken-3-64/releases) and extract everything to a folder.
2. Put the `.bin` and `.cue` files of your disc (USA, `SLUS-00402`) there, as split tracks or a single `.bin`.
3. Double-click **BUILD ROM.bat**. In a few minutes `Tekken 3 64.z64` shows up in the same folder.

64-bit Windows and 2 GB of free space. Nothing to install. The package contains neither the ROM nor any game files: graphics, sounds and movies come from your disc during the build.

## Building

Linux or WSL2, with `python3` and `numpy`, `ffmpeg` (with libx264), `gcc`, `make` and [libdragon](https://github.com/DragonMinded/libdragon) (`preview` branch, commit `39d0d609`). The disc must be in `.bin` and `.cue` form with split tracks: track 1 holds the game and track 2 holds one song.

```bash
git clone https://github.com/Sunshinin11/Tekken-3-64.git
cd Tekken-3-64
# once, inside the libdragon folder: git apply tools/libdragon.patch && make install && make tools-install
export N64_INST=/opt/libdragon
python3 tools/extract_disc.py "Tekken 3 (USA) (Track 1).bin" "Tekken 3 (USA) (Track 2).bin"
python3 tools/build_media.py      # a few minutes
make -j
```

The ROM is written to `tekken3_64.z64` (64 MB). SHA-1 of the tracks used: `68f32a8657376cb4d4504c160fd5e8ae4a4f18d6` and `ba8cbc6a371250a92b3d12c1154f489bd6b4b70b`.

| Folder | Contents |
|---|---|
| `src/game` | game logic |
| `src/n64` | the port: drawing, RSP microcode, sound, movies, saves and system |
| `src/psx` | headers only: types and names used by the logic |
| `tools` | disc extraction and conversion to N64 formats |
| `tools/windows` | ROM builder for Windows (`faz_pacote.sh` makes the ZIP) |

## What is still PS1-shaped

There is no CPU, GPU, GTE, SPU or memory card emulation. The code still keeps parts of the original layout:

- the interface, effects and floor reach the renderer as a list of PS1-format primitives, read by the code that drives the RDP;
- textures are organized in pages, in a 1024 x 512 area, as in PS1 video memory;
- the logic's 3D math uses the original precision, so that hits land the same way;
- some system functions keep their PS1 library names, rewritten for the N64 or empty.

## Limitations

- Requires the Expansion Pak.
- No rumble: the Controller Pak uses the Rumble Pak slot.
- No PS1 reverb.
- In the ares-64 emulator, movies show vertical stripes. That comes from the emulator.

## Credits

N64 port: [Sunshinin11](https://github.com/Sunshinin11). Based on the [psxports/Tekken3-xport](https://github.com/psxports/Tekken3-xport) decompilation and the [psxports/xport](https://github.com/psxports/xport) library, both under the MIT license ([src/game/LICENSE](src/game/LICENSE), [src/psx/LICENSE](src/psx/LICENSE)). Boot logo: see [assets/intro](assets/intro/README.md). Non-profit educational project; Tekken belongs to Bandai Namco.
