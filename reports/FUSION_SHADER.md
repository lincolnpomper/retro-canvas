# Correção do shader de Fusion — 2026-10-31

Com autorização para fechar/reabrir o jogo, criadas cópias dos arquivos de save
e states existentes e de system.cfg no console:
`/storage/roms/ports/dual-screen-companion/backups/shader-fusion-20261031-095317`.
RetroArch encerrado por QUIT após conferir o conteúdo via GET_STATUS.

Identificada configuração herdada `gba.shaderset=handheld/lcd3x.glslp`.
Usado set_setting nativo para configurar somente o jogo:

```
gba["Metroid - Fusion (U)(GBANow).zip"].shaderset=none
```

Frontend reiniciado para reler configuração, com control center ativo.
Jogo reaberto pelo dispatcher instalado do frontend, com emulator=retroarch,
core=mgba (sem companion), executando o runemu normal. Não foi navegação pela UI
do frontend. Nova linha de comando sem --set-shader; append config confirmou
`video_shader_enable = "false"`.

LOAD_STATE carregou o slot 0 original. O log mantém o aviso de formato antigo,
mas não houve erro de carga nessa tentativa. Captura
`console-companion/fusion-shader-fixed.png` mostra gameplay correto.

Durante abertura, RetroArch ficou lado a lado com o frontend na superior.
Aplicado somente comando de janela nesta sessão: mover RetroArch para DSI-2,
fullscreen enable e focus. Nenhuma regra persistente de Sway adicionada.
Não comprovado ainda o comportamento do painel inferior ou posicionamento
automático em futuras aberturas. Jogo deixado aberto para o usuário.
