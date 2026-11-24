# Super Metroid nativo no Mac — 21/11/2026

Perfil `super-metroid` integrado ao mesmo executável C++/SDL2 de Fusion.
Build Release ARM64 e **53 verificações nativas** passaram. Foram mantidos os
casos GBA e adicionados gameplay/mapa simulado SNES, demo automático rejeitado,
reserva inválida, super mísseis inválidos e protocolo READ_CORE_RAM.

## Core, ROM e transporte

- RetroArch 1.22.2 com `snes9x_libretro.dylib` já instalado no Mac.
- ROM própria NTSC Japan/USA (En,Ja), SHA1
  `da957f0d63d14cb441d215462904c4fa8519c613`, CRC32 `d63ed5f8`.
- Confirmado no core instalado: `READ_CORE_MEMORY 7e0998 2` retorna
  `no memory map defined`. `READ_CORE_RAM 998 2` fornece o estado real.
- O adaptador converte endereços SNES WRAM para offsets de achievements
  subtraindo `0x7E0000`, somente nos 128 KiB de WRAM. Não lê ROM por esse caminho.
- Identidade no runtime: CRC32 + sistema `super_nes`. SHA1 conferido no launcher;
  diferentemente do GBA, o cabeçalho da ROM não é relido via UDP.

## Gameplay observado

Sessão `runs/native-3ssOlSZF`, com ROM copiada e sem save de origem, configuração
isolada e menu RGUI. O menu foi fixado na sessão para evitar a falha encontrada
no carregamento de texturas Ozone da instalação local; nada foi alterado na
configuração normal do RetroArch.

Um replay BSV de teste abriu a partida nova. A introdução foi acelerada pelo
controle de fast-forward do RetroArch; ao detectar gameplay, voltou à velocidade
normal. Nenhuma memória foi escrita. Coleta e desenho foram feitos pelo
executável nativo; os comandos de diagnóstico não fazem parte do companion.

- **485 amostras:** 408 LIVE, 9 PAUSED, 61 WAITING, 7 DISCONNECTED iniciais.
- Energia **99/99**, conferida com o HUD capturado do jogo.
- Área **6 (Ceres)**, ponteiro de sala **0xDF45**, coordenadas e relógio lidos.
- Mísseis, supers e power bombs ficaram **0/0**, condizentes com partida nova.
- Pausa pelo RetroArch preservou os dados. Menus/transições não publicaram dados.
- Mediana da coleta válida: **76 ms** neste Mac; não é benchmark do aparelho.
- A ROM de origem manteve o mesmo SHA1. Nenhum save do usuário foi aberto.

O teste principal terminou por limite de 100 segundos ainda em LIVE. A ausência
de conexão após a saída foi conferida separadamente com o binário final
(`runs/sm-input/disconnected.jsonl`), retornando DISCONNECTED sem valores.
Não alegar um teste real de transição LIVE → DISCONNECTED nessa sessão; esse
comportamento continua coberto pelo leitor simulado e pelo teste anterior GBA.

O build final também foi conectado por dois segundos ao Snes9x durante a partida,
com coleta e captura LIVE em `runs/sm-input/final-build.jsonl` e `final-captures/`.
Resumo: [super-metroid-mac-summary.json](super-metroid-mac-summary.json).

![Painel nativo com dados reais](super-metroid-native-live.png)

![HUD real de Super Metroid em Ceres](super-metroid-gameplay.png)

## Reprodução e limites

O gerador BSV de teste agora também existe em C++, sem precisar de Python:

```sh
./scripts/build-native-local.sh
./build/native/make-test-replay tests/replays/super-metroid-start.txt \
  /caminho/novo.bsv d63ed5f8 60000
./scripts/dev-local.sh "/caminho/Super Metroid.sfc" \
  --replay /caminho/novo.bsv --frames 60000 --seconds 600
```

A timeline usa máscaras libretro, não máscaras GBA. É específica do leitor
BSV 1.22.2, sem checkpoint, seeking ou rewind. Sua finalidade é abrir uma partida
vazia, não navegar automaticamente por Zebes. O launcher também serve para
jogar manualmente, sem `--replay`.

**Ainda pendente:** mapa do jogo em gameplay real, dano/recarga, aquisições e
consumo de munição, transições entre salas e carga de states. O estado 15 de
mapa foi conferido na fonte e no teste simulado. Não confundir com PAUSED do
RetroArch. Validar esses casos com um save de progresso maior. Reservas e
flags são coletadas, mas não têm apresentação própria na interface inicial.

Somente a ROM NTSC identificada foi usada. Hacks, PAL, traduções e header de
copiador não são aceitos. Windows, Linux ARM64 e console continuam pendentes.
