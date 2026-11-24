# Super Metroid com assets PNG — 22/11/2026

## Resultado manual no Mac

Rodou a ROM NTSC local no RetroArch/Snes9x com o save Shadow Strider copiado
para uma sessão isolada, pixels quadrados, escala 1×, filtro/shader desativados.
A captura do framebuffer saiu com **256×224 pixels**, sem redimensionamento ou
correção para 4:3. Sessão `runs/native-8jUhIXpo`.

![Captura nativa usada nos recortes](../assets/super-metroid/reference-native.png)

Os recortes preservam os pixels coloridos; preto do fundo vira transparência.
A energia tem 8×6 pixels incluindo espaçamento; os ícones de munição, 24×16.
A variante de energia vazia deriva do mesmo PNG com opacidade dividida por 4.
O PNG antigo fornecido por Lincoln foi preservado como
`assets/super-metroid/reference-scaled-original.png` e não é usado no layout.

## Painel com dados reais

![Painel final com PNGs](super-metroid-png-live.png)

Conferidos: energia 1499/1499, mísseis 230, supers 50 e power bombs 50, estado
LIVE e sala 0x91F8. Coleta registrada em `runs/png-assets-work/final-live.jsonl`.
As três barras de munição foram removidas. A energia repete o PNG e revela sua
proporção por recorte; não comprime a textura conforme o valor muda. É uma barra
proporcional do companion, não a lógica original de contagem de tanques.

Texto também vem de `assets/shared/font.png`. O renderer ativo usa cópia de
texturas e clipping, sem chamadas de preenchimento/desenho de retângulos. A
limpeza de fundo do canvas permanece. Não houve nova escrita em memória de jogo.

## Conferência visual da energia baixa

![Prévia simulada de energia baixa](super-metroid-png-low-energy.png)

Essa imagem é explicitamente SIMULATED (15/499). Confere o recorte da textura
cheia e a versão de baixa opacidade por baixo; não é uma captura de dano real.

`./scripts/capture-session.sh` foi executado e gerou outra captura LIVE e log
em `runs/native-8jUhIXpo/panel-5giiqqha/`. A captura nativa do RetroArch também
foi solicitada pelo script. Fechar a janela extra não encerra o jogo principal.

Build ARM64 e as duas suítes CTest existentes passaram. Foram adaptados os
casos antigos de barra para PNG; não foi adicionada uma nova bateria de testes.
Os originais de ROM/save foram preservados pelo launcher de sessões isoladas.
