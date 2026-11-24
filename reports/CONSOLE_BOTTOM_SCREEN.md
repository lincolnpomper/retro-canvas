# Iluminação inferior — 2026-10-31

O usuário mudou `BOTTOM SCREEN CONTENT` de OFF para Virtual Console.
Confirmado no aparelho: `rocknix.bottomscreen.type=vc`.

Teste isolado pelo dispatcher normal do frontend:
`runs/normal-route-d7t_plyb` no console. Antes de iniciar o RetroArch,
backlight0 e backlight1 estavam em 1083. Durante RetroArch + companion,
backlight0 caiu para 0. Portanto essa opção, sozinha, não resolveu a
iluminação física do companion.

`/usr/bin/vertical-check` usa esse ajuste para iniciar o painel lowerdeck.
O companion reserva `/run/lowerdeck.pid` para evitar dois painéis concorrentes.
Já o control center do RetroDualStation contém uma rotina independente:
`AUTO_DIM_EMUS = ("RetroArch", "PortMaster")`; ao detectar novo PID de
RetroArch, chama `cc.screen_off()` e marca `cc.screen_auto = True`, sem
consultar `rocknix.bottomscreen.type` nesse trecho.

Capturas do compositor não comprovam iluminação física. Ainda falta resolver
a integração com esse controle de iluminação e validar touch no aparelho.
Nenhuma lógica própria de brilho ou alteração do control center foi aplicada
neste teste. Mantida a opção Virtual Console escolhida pelo usuário.

## Política implementada no launcher

O launcher agora lê `system.cfg` antes de identificar/carregar a ROM.
Com OFF, executa diretamente runemu via `exec`: não cria coletor, renderer,
logs de telemetria, reserva de lowerdeck ou mudanças de layout. Com vc,
somente jogos/perfis habilitados iniciam o companion. Jogos incompatíveis
também seguem diretamente para runemu. A escolha é relida em cada abertura.
Não há daemon residente. A integração opcional `mgba-companion` continua
necessária; este ajuste não registra automaticamente todos os jogos nela.

39 testes Python passaram. O dry-run no console com vc confirmou Fusion
habilitado. Ainda está pendente a coordenação com o auto-dim do RetroDualStation;
esta política de inicialização, por si só, não corrige a iluminação física.

## Validação física sem o control center

Serviço `rds-controlcenter.service` parado temporariamente via systemctl stop,
sem disable, sem modificar sua configuração e mantendo essway/frontend ativo.
Teste manual isolado: `runs/normal-route-27aiirxt`, wrapper `wrapper-qc55m492`.
Com RetroArch e renderer ativos, backlight0 permaneceu em 1166. Captura:
`console-companion/without-controlcenter.png`.

O usuário confirmou no aparelho que vê o companion, consegue tocar nas abas
Dados, Itens e Progresso e continua usando os controles/menu do jogo na tela
principal sem perda de foco percebida. Isso valida a interação física neste
teste, além das verificações anteriores por captura e Sway.

O conflito de iluminação foi isolado no control center. Não é necessário
remover todo o RetroDualStation para este teste. Ainda falta implementar e
validar a coexistência com o serviço ativo. O teste manual foi deixado aberto;
o menu Anbernic do control center fica indisponível enquanto o serviço estiver
parado. Sua configuração de inicialização permanece intacta.

## Abertura posterior na tela inferior

Após o usuário fechar/reabrir o jogo, informou que mGBA abriu embaixo.
Na inspeção seguinte já não havia RetroArch ativo; o frontend estava associado
ao output DSI-1, com fullscreen global e foco nesse output. RetroArch usava
`video_monitor_index=0` (seleção automática).
Frontend movido de volta a DSI-2. Adicionada regra persistente específica em
`/storage/.config/sway/config`, com backup `config.before-companion-mgba-output`:

```
for_window [app_id="com.libretro.RetroArch" title="^RetroArch mGBA"] move container to output DSI-2
```

Sway recarregado com sucesso; frontend confirmado em DSI-2/global fullscreen.
A regra não corresponde aos títulos de outros cores. Falta confirmação física
em uma nova abertura feita pelo usuário. Control center continua parado.

## Reversão solicitada pelo usuário

O usuário confirmou abertura na tela superior, mas relatou que o painel inferior
de gerenciamento de saves aparece e desaparece ao toque, impedindo interação.
Solicitou reverter os ajustes temporários.

Sem RetroArch ou renderer ativos na verificação, restaurado integralmente
`sway/config` a partir de `config.before-companion-mgba-output` (diff mostrava
apenas a regra adicionada para mGBA), recarregado Sway e reativado
`rds-controlcenter.service`. Serviço e essway confirmados ativos; configuração
restaurada idêntica ao backup. Preservada a opção vc escolhida pelo usuário,
a instalação opcional do companion e os saves. O teste de shader não havia
alterado configuração persistente. A coexistência dos painéis segue pendente;
o cenário temporário sem control center não deve ser considerado solução final.
