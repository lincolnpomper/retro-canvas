# RG DS Plus — primeiro smoke test nativo, 22/11/2026

Resultado: o companion C++17/SDL2 atual executou no aparelho e desenhou o cenário
simulado de Mario na tela inferior. Não é validação de gameplay nem release.

## Ambiente observado por SSH

- ROCKNIX nightly 20261025, branch next, build
  `651150fc88a8ee40e3f8e69c6d36feb6b005bde5`.
- Kernel Linux 7.2.11, aarch64.
- RetroArch 1.22.2, SDL2 2.32.10; cores Snes9x e mGBA presentes.
- Sway/Wayland: DSI-2 superior e DSI-1 inferior, ambas 1024×768, escala 1.
- EmulationStation personalizado: `/storage/stock-dual/menu/emulationstation`,
  resolução 2048×768, fullscreen global. O processo original permaneceu ativo.

## Build e isolamento

Build Linux ARM64 em Docker, GCC 13.3/SDL2 2.30.0, usando a imagem local já
existente `stock-dual-es:20261025-screenscraper`. O script usa `docker cp`, pois
a pasta do projeto não está compartilhada com Docker Desktop.

```sh
ROCKNIX_BUILD_IMAGE=stock-dual-es:20261025-screenscraper ./scripts/build-rocknix-local.sh
```

Sem override, o script pode criar `dual-screen-build:ubuntu24.04` a partir de
`tools/rocknix/Dockerfile`; essa imagem nova ainda não foi construída neste teste.
O build de produção desativa BUILD_TESTING e não precisa de Python no target.

SHA-256 do executável testado:
`03b663887e57e858558eec0f19ea5aa59c28cb1b3a9a918a47d46d12204bbb28`.
Tamanho: 786544 bytes. As dependências dinâmicas foram encontradas no aparelho.
Os quatro layouts passaram por `--validate-layout` executado no próprio console.

Copiado somente para a sessão isolada
`/storage/dual-screen-native-tests/native-94ba9595`, incluindo assets, perfis e
dados simulados de desenvolvimento. As instalações antigas em Ports não foram
substituídas. Nenhuma ROM ou save foi usado neste smoke test.

## Teste visual e restauração

Com `SDL_VIDEODRIVER=wayland`, app id temporário `dual-screen-native-test`,
perfil `super-mario-world`, cenário `reserve-feather`, escala 3 e limite de 8 s:

1. Registrado o estado original do Sway.
2. Retirado temporariamente o fullscreen global do EmulationStation.
3. A janela do companion foi movida por PID para DSI-1 e posta em fullscreen
   apenas nessa saída, por comandos Sway em memória.
4. Capturadas as duas saídas com grim; registrado o estado de janelas e backlights.
5. Companion encerrou com código 0. Restaurados fullscreen global e foco do ES.

O canvas de 320×240 foi desenhado em 960×720 com margens pretas de 32 pixels
nas laterais e 24 em cima/embaixo, preservando escala inteira. A caixa reserva
e o item azul apareceram nas posições calculadas pelo container.

Durante o teste, os dois backlights informaram brilho 1332. Capturas do
compositor e brilho não substituem confirmação física pelo usuário.

Antes/depois: mesmo PID do EmulationStation (2007), mesmo retângulo 2048×768,
fullscreen global 2 e foco restaurados. Nenhum companion ficou executando.
Não foram editadas configurações persistentes nem parados serviços do frontend.

- [Captura superior](console-native-workshop-top.png)
- [Captura inferior](console-native-workshop-bottom.png)

Logs completos e snapshots locais: `local/device-tests/native-94ba9595/`.
O driver Mali imprimiu uma mensagem sobre `large_page_conf` durante a
inicialização; o desenho e a saída normal foram concluídos.

## Próximo teste necessário

Executar RetroArch com cópia isolada de ROM/save, verificar leitura UDP real,
mudanças de valores, foco dos controles e saída conjunta. A integração normal
com o launcher/frontend, lowerdeck, suspensão e iluminação ainda está pendente.
