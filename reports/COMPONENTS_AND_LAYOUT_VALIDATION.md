# Componentes e validação geométrica — 22/11/2026

## Entrega

Os quatro pacotes usam layout v2: componente, x e y, sem tamanho ou escala por
objeto. O loader obtém dimensões dos PNGs e aplica uma escala única ao painel.
Catálogo geral em `assets/COMPONENTS.md` e catálogos humanos/JSON por jogo.

Mario tem `reserve.box`, seleção automática `reserve.item` e as variantes
`.mushroom`, `.flower`, `.star`, `.feather`. A lógica existe e foi exercitada
com PNGs pequenos de fixture; a arte desses componentes ainda precisa ser
fornecida. Não foi apresentada uma prévia falsa de arte final desses itens.
Componentes não selecionados não exigem PNGs.

## Testes e capturas

- Build C++ concluído e duas suítes CTest existentes passaram, incluindo tamanho
  nativo, proibição de width no layout, omissão de componentes, seleção de item
  e escala global.
- Prévia Super Metroid a 2×: PNG de 512×448 para canvas nativo de 256×224.
- Prévia Mario a 2×: mesmo canvas/escala, com posição do valor de tempo corrigida.
- O log real da sessão RetroArch `runs/native-9CIaW53g` reportou framebuffer
  1024×896 com backing Retina 2. O companion iniciado em 1× identificou e
  adotou 2×, registrado em `runs/components-work/framebuffer-scale.jsonl`.
  Leituras de log de framebuffer 1× e redimensionado 2× também são verificadas.
- Os captures desta etapa são prévias SIMULATED, não nova validação de gameplay.
  A observação de escala usa as dimensões efetivas reportadas pelo driver atual;
  outros drivers preservam a escala inicial do launcher.

![Prévia de componentes de Super Metroid em 2x](components-super-metroid-2x.png)

![Prévia de componentes de Mario em 2x](components-mario-2x.png)

## Validador de geometria

`./scripts/validate-layouts.sh` passou nos quatro layouts atuais. O texto da
saída está em [layout-geometry-validation.txt](layout-geometry-validation.txt).

Na primeira execução detectou uma colisão real entre `time.label` e
`time.value` no Mario. A coordenada do valor foi corrigida e a execução repetida.

O self-test confirma bordas encostadas, interseção de 1 pixel, PNG fora do
canvas, condições de variantes mutuamente exclusivas e omissão de todos os
componentes. Uma fixture negativa em `runs/components-work/geometry-negative`
também foi executada pela CLI: detectou uma colisão de 1×8 pixels e uma imagem
fora do canvas, retornando código 1.

O script usa apenas Python padrão e valida CRC dos PNGs. Não exige emulador,
ROM, display ou Pillow. As caixas consideram toda a dimensão do arquivo,
inclusive padding transparente. Sobreposições de composição intencional podem
ser autorizadas por par, mantendo a verificação de limites.

A futura pipeline GitHub está anotada em `docs/VALIDATE_LAYOUTS.md`; não foi
criado workflow nem repositório remoto nesta etapa.
