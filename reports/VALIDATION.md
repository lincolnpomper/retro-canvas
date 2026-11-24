# Validação da POC — 30/10/2026

## Ambiente e método

Anbernic RG DS Plus, ROCKNIX nightly 20261025, AArch64 Cortex-A55,
glibc 2.44 e SDL 2.32.10 do sistema. Binário compilado no Mac com Zig 0.16.0
para aarch64-linux-gnu.2.31, libmgba 143adf5aa. Nenhum Docker foi usado.
Vídeo Wayland/Sway, áudio PulseAudio 48 kHz estéreo, controle reconhecido
como `InputPlumber GameController`.

ROM US AMTE: SHA1 ca33f4348c2c05dd330d37b97e2c5a69531dfe87.
Save usado: cópia do `.srm` compartilhado de Metroid Fusion. Os testes não
escreveram no arquivo de origem; SHA256 antes/depois permaneceu igual.
Cada teste ficou em sessão independente dentro da instalação da POC.
Nenhum jogo estava rodando ao iniciar; o frontend permaneceu instalado e
voltou após a saída da POC.

Dois testes gráficos automatizados via replay:

1. `fire-and-pause.txt`: 3300 frames (~55 s), carregar slot 1, caminhar,
   disparar três mísseis, pausar, voltar, desligar/ligar painel.
2. `benchmark-idle.txt`: 4500 frames (~75 s), carregar o mesmo slot, ficar
   parado na sala de save; painel ligado, desligado e ligado. Sem captura por
   frame. Uma captura externa com grim ocorreu aos ~35 s, fora dos intervalos
   resumidos abaixo.

Amostras de troca de painel e inicialização foram excluídas dos intervalos.
Velocidade usa ciclos emulados/frequência do core, em vez de FPS da interface.
CPU abaixo é consumo do processo, normalizado para **um núcleo** (100% = um
núcleo totalmente ocupado); não representa porcentagem da CPU total do aparelho.
Não houve controle de temperatura, governor, frequência ou processos de fundo.

## Resultados

| Painel | Intervalo útil | Velocidade emulada | Core por frame | CPU do processo |
|---|---:|---:|---:|---:|
| Ligado | 11,184 s | 100,00% | 3,541 ms | 35,30% de um núcleo |
| Desligado | 11,050 s | 100,00% | 3,355 ms | 32,94% de um núcleo |
| Ligado novamente | 12,056 s | 99,99% | 3,397 ms | 34,27% de um núcleo |

Pico de RSS: **48,58 MiB**. Não houve perda sustentada de velocidade nos
intervalos selecionados. A variação de CPU é pequena nesta execução, mas uma
única sequência curta não determina o custo exato do painel nem desempenho
em outras salas ou sessões longas.

- Energia lida: **499/499**, compatível com HUD (quatro tanques + 99).
- Mísseis: **70 → 69 → 68 → 67**, com máximo 70 preservado.
- Pausa e carregamento/transições: perfil indisponível; volta a válido no gameplay.
- Painel desligado: nenhuma leitura do perfil; emulação continua.
- JSONs de outputs antes/depois: mesmos nomes, posição, dimensões, ativo e power.
- Save original: verificação SHA256 antes/depois passou.
- Screenshot `console-gameplay.png`: jogo na metade esquerda do desktop Sway
  (DSI-2, tela superior física) e painel na direita (DSI-1, tela inferior).

O teste de disparos foi feito antes da correção do áudio; seu CSV é evidência
de leitura de memória e navegação, **não** o benchmark final de desempenho.

## Áudio: correção descoberta no teste

O jogo mudou a taxa nativa de 32768 para 65536 Hz. A implementação inicial
não acompanhava isso, aumentando a fila e descartando áudio. Foi substituída
por SDL_AudioStream, convertendo a taxa corrente para saída fixa de 48000 Hz.
Na repetição final: **zero descartes por excesso**, fila entre **1480 e 16620
bytes** nos trechos após frame 1900 (~8–87 ms de áudio estéreo S16 a 48 kHz).
Isso demonstra fila controlada no teste, não ausência de estalos nos
alto-falantes. Não houve inspeção auditiva nem medição de underruns do servidor.
Ainda não há correção adaptativa de drift entre relógio e dispositivo sonoro.

O driver GPU escreve `arm_release_ver` no stdout na inicialização. O binário
agora oferece arquivo dedicado de métricas para não misturar esse texto ao
CSV; os CSVs desta medição preservam o prefixo original. `analyze.py` o ignora
explicitamente antes de ler o cabeçalho, sem descartar amostras de dados.

## Reproduzir a análise

`python3 reports/analyze.py` reprocessa os CSVs brutos, confirma sequência de
mísseis, zero descartes no benchmark e equivalência de outputs, e grava
`reports/summary.json`.

Testes automatizados locais: 3 testes Python de isolamento/rejeição de ROM e
um executável C que verifica validade do perfil em menus, transições, zero
de energia e valores inconsistentes. Todos passaram.

## Limites

Energia mudando por dano/recarga e morte ainda precisam ser verificadas.
Reconhecimento do controle não prova resposta física dos botões, reconexão ou
atalhos. É necessário testar isso no aparelho, junto com áudio audível.
Não foram implementados recursos diários do RetroArch: save states, shaders,
remapeamento, menu, achievements etc. Este aplicativo usa libmgba diretamente.
A execução paralela ao RetroArch exigiria outro mecanismo de comunicação.
