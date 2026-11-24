# Companion + RetroArch no Mac — validação em 31/10/2026

Foi testado o **novo software separado**, e não apenas um coletor de informações
sobre o RetroArch. O RetroArch executou o jogo com o core mGBA; o cliente Python
leu memória por UDP local e o processo SDL exibiu os dados em outra janela.
O renderer não emula e não abre áudio/controle.

## Teste real

RetroArch 1.22.2 instalado no Mac, core mGBA já instalado, ROM US AMTE confirmada
por SHA1. Configuração, ROM e save de teste em `runs/retroarch-5zp8_jnn`, sem
usar a configuração normal do usuário. O SHA256 do save original foi conferido
antes/depois e permaneceu igual. A cópia da sessão pode mudar normalmente.

O teste usou `--play-replay`, recurso nativo do RetroArch. O gerador do replay
segue o leitor BSV da versão 1.22.2; não escreve memória nem sintetiza teclas do
macOS. A interface de controle gráfico do Mac não estava autorizada, por isso
não foi usada para navegar o jogo. Replay e perfil verificam coisas distintas:
replay fornece botões ao jogo, e o companion consulta o estado resultante.

A sequência carregou o primeiro save de Fusion, caminhou, disparou três vezes,
abriu o mapa, voltou e encerrou em 3900 frames. O companion continuou rodando
por alguns segundos para verificar desconexão. Dados brutos em
`companion-mac.jsonl`; resumo e contagens em `companion-mac-summary.json`.

- Energia lida: 499/499, compatível com os quatro tanques + 99 do HUD.
- Mísseis: 70 → 69 → 68 → 67, máximo 70.
- No mapa: estado `MAP`, energia 499/499 e mísseis 67/70 preservados.
- Power bombs 10/10, área 4, sala 1, tempo de jogo, posição e flags foram
  efetivamente lidos da memória do core em gameplay/mapa. Seu significado vem
  da fonte documentada; nem todos esses campos foram comparados visualmente
  com telas de inventário nesta execução.
- Pausa do RetroArch: estado `PAUSED` com dados ainda disponíveis.
- Título/transições inconsistentes: `WAITING`, sem quadro antigo.
- Encerramento do RetroArch: `DISCONNECTED`, sem valores remanescentes.

## Correção motivada pela observação do usuário

A primeira versão só aceitava gameplay, então apagava o painel ao abrir o mapa.
Agora os modos de mapa são separados por jogo (Fusion 3, Zero Mission 5), com
validação dos contadores e guards de modo/submodo/área/sala antes/depois.
Não é um cache indefinido: desconexão, troca de conteúdo e inconsistência
continuam invalidando os dados. `companion-MAP.png` mostra a janela exportada
pelo próprio renderer durante o teste real; não é a prévia `DEMO`.

## Testes e limites

27 testes Python passaram. Há testes de todos os três perfis por UDP local
simulado, identidade errada, truncamento, resposta sem mapa de memória, timeout,
contadores inconsistentes, mudança de sala/conteúdo durante leitura, pausa e
mapa. O executável original de validação de perfil C também continua disponível.

O renderer ARM64 foi compilado, mas esta fase não foi instalada/testada no
console offline. Zero Mission e FE8 ainda não tiveram gameplay real validado
no RetroArch nesta entrega. FE8 é opt-in, pois ainda falta uma regra confiável
para a validade da última unidade ativa fora do mapa tático.

Sem snapshot atômico no protocolo: os guards reduzem misturas, mas não provam
que todos os bytes vieram do mesmo frame. Coleta em lotes reduz latência. Os
números de duração no resumo são tempo de consulta no Mac, não benchmark de
CPU/memória do companion no RG DS Plus. Áudio/controles ficam no RetroArch e
não foram objeto de nova avaliação auditiva/física nesta execução.
