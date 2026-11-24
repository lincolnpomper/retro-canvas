# Painéis JSON no Mac — continuação de 21/11/2026

## Resultado

O mesmo executável C++17/SDL2 abriu os layouts de Super Metroid e Super Mario
World conforme o perfil identificado no Snes9x real. As novas regras de Mario
não passam pelo interpretador de energia/munição de Metroid. Nenhuma memória
emulada foi escrita e nenhuma ROM/save de origem foi modificada.

Build Release ARM64 concluído. **78 verificações nativas + 41 de layout e
renderer = 119**, distribuídas em duas suítes CTest, passaram. Os casos incluem
identidade, transição, pausa, limites, vidas menos um, score do jogador ativo,
dígitos do timer, seleção automática de layout, PNG, mudança de cor por reload,
retenção do layout após JSON/PNG inválido e remoção de dados na desconexão.
Recarga foi verificada pela API usada pelo F5; o teclado físico não foi usado.
Todos os pacotes de layout e seus cenários passaram no validador. O script de
referências verificou 186 arquivos de 11 repositórios, incluindo `smw_00.c`
fixado na mesma revisão já usada no mapa de memória de Mario.

## Super Metroid

Sessão `runs/native-rE4idH7e`, ROM copiada, sem save de origem, replay de início.
485 amostras: 56 LIVE, 138 PAUSED, 138 WAITING e 153 DISCONNECTED. As falhas de
conexão iniciais aconteceram durante a inicialização/suspensão da sessão gráfica;
não devem ser interpretadas como benchmark do companion.

- Energia real 99/99 em Ceres e sala 0xDF45.
- Layout `assets/super-metroid/layout.json` selecionado automaticamente.
- Captura LIVE e pausa do RetroArch com dados preservados.
- O binário final foi conectado separadamente à mesma sessão para captura PAUSED:
  `runs/continuation-20261121/sm-paused.jsonl`.
- A ROM de origem manteve SHA1 `da957f0d63d14cb441d215462904c4fa8519c613`.

![Super Metroid, dados reais no layout JSON](super-metroid-json-paused.png)

**Ainda pendente:** mapa real, dano/recarga, aquisição/consumo de munição,
transição entre salas e carga de state com progresso maior. Este teste não
amplia a cobertura de gameplay avançado do relatório anterior.

## Super Mario World

ROM US sem header, CRC `b19ed489`, SHA1
`6b47bb75d16514b6a476aa0c73a683a2a4c18765`, conferido novamente após os testes.
Cópias em sessões isoladas, sem ler save de origem.

- `runs/native-GkdLmIWo`: 15 LIVE, 163 PAUSED, 54 WAITING, 1 DISCONNECTED.
  Modo 0x14 na casa do Yoshi (nível 0x28), cinco vidas, zero moedas e score,
  tempo zero. A pausa interna do jogo foi detectada com `pause=1`, embora o
  RetroArch continuasse PLAYING.
- `runs/native-1vbJ5LLL`: replay revisado sem Start nas confirmações posteriores,
  para não pausar a partida inadvertidamente. 23 LIVE, 128 WAITING e 330
  DISCONNECTED. A sessão terminou ao atingir o limite de frames, e o companion
  permaneceu coletando DISCONNECTED sem valores antigos até seu limite de tempo.
- O painel selecionou `assets/super-mario-world/layout.json` e desenhou vidas,
  moedas, score, tempo e IDs de power-up/item. Captura abaixo é de dados reais,
  não da prévia simulada.

![Super Mario World, leitura real inicial](super-mario-world-json-live.png)

**Limite importante:** o replay não chegou a uma fase normal com timer e moedas
variando. A casa do Yoshi tem tempo zero. Não considerar dano, coleta, incremento
de score, power-ups, Luigi ou morte como validados em gameplay real. Conversões
e rejeição de valores inválidos têm referência no código fixado e testes
simulados, mas a validação real desses casos ainda é necessária.

## Reprodução

```sh
./scripts/build-native-local.sh
ctest --test-dir build/native --output-on-failure
./scripts/preview-layout.sh super-mario-world-us normal
./scripts/preview-layout.sh super-mario-world-us low-time
./scripts/dev-local.sh "/caminho/Super Mario World (U).smc"
```

Para jogar, o launcher define setas para direcional, Z para B, X para A,
A para Y, S para X, Enter para Start, Shift direito para Select, Q/W para L/R.
Fechar o companion encerra apenas o RetroArch iniciado por aquela sessão.
Use a sessão manual para entrar em Yoshi's Island 1 e comparar moedas, timer,
pontuação e power-up no HUD original e no painel.

Os replays são ferramentas de teste BSV específicas de RetroArch 1.22.2;
não são uma automação confiável de navegação em qualquer fase. Fonte textual
em `tests/replays/super-mario-world-start.txt`. Resumo das amostras em
`runs/continuation-20261121/summary.json`.

## Próximos passos

1. Completar os casos reais pendentes antes de anunciar suporte completo.
2. Incorporar PNGs de um designer e conferir o mesmo pacote em prévia e gameplay.
3. Validar Windows e portar a integração de janelas para o aparelho.

O estado desta etapa permanece local. Não foi criado repositório público,
nenhum comentário foi enviado ao Reddit e nada foi instalado no console.

## Atualização — save público de Super Metroid confirmado

O save de Shadow Strider obtido no Zophar’s Domain foi carregado em cópia
isolada na sessão `runs/native-k4Utfkam`, usando a ROM NTSC já identificada.
Foram observadas amostras LIVE (modo 8) e MAP (modo 15), em Crateria, com
energia 1499/1499, 230 mísseis, 50 supers, 50 power bombs e 400 de reserva.
Isto confirma o mapa real e a leitura de inventário avançado, anteriormente
pendentes. Dano, consumo de munição e transições entre salas continuam pendentes.

O SHA-256 do save público original foi idêntico antes/depois. Resumo em
`runs/test-saves/super-metroid-validation.json`. A tentativa de Mario com save
96 saídas não chegou ao gameplay pelo replay; não conclui incompatibilidade.

![Save público carregado, mapa real](super-metroid-downloaded-save-map.png)
