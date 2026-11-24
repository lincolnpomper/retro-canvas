# RG DS Plus — Super Metroid com dados reais, 22/11/2026

Resultado positivo: RetroArch/Snes9x na tela superior e companion C++ na inferior,
com leitura real via UDP. Confirmados gameplay, movimento, consumo das três
munições, mapa interno, pausa do RetroArch, retomada e desconexão ao encerrar.

## Ambiente e isolamento

Mesmo ROCKNIX nightly 20261025 e EmulationStation personalizado descritos no
[smoke test](RG_DS_PLUS_NATIVE_SMOKE.md). RetroArch 1.22.2 e Snes9x 1.63.
ROM própria Japan/USA, SHA-1 `da957f0d63d14cb441d215462904c4fa8519c613`,
CRC32 `d63ed5f8`. Save público avançado previamente validado no Mac, copiado
para `test-input/super-metroid.srm` da instalação isolada.

Cada execução do novo `scripts/test-console.sh` cria sua própria cópia da ROM,
save, configurações e logs. Os hashes SHA-256 das duas fontes ficaram idênticos
antes/depois. Não houve escrita de RAM por comandos de diagnóstico.

O novo Port `/storage/roms/ports/Dual Screen Native Test.sh` chama esse launcher
na instalação de teste `/storage/dual-screen-native-tests/native-94ba9595`.
Os Ports antigos foram preservados. Nesta etapa o launcher foi executado por SSH;
a seleção desse novo item no menu de Ports ainda precisa de conferência física
e pode exigir atualização da lista de jogos. A abertura normal do SNES não foi
alterada nem deve ser confundida com esta entrada de teste independente.

## Diferença de protocolo corrigida

No console, a resposta real foi:

```text
GET_STATUS PLAYING Snes9x,game,crc32=d63ed5f8
```

O build do Mac reportava `super_nes`. Os perfis SNES agora declaram explicitamente
`status_identities: ["super_nes", "Snes9x"]`. O runtime continua exigindo CRC
exato e validações de estado/valores. Testes nativos verificam o alias aceito,
a rejeição de nomes desconhecidos e que o alias não contorna a identidade da ROM.
A primeira sessão, que rejeitou o nome desconhecido, foi encerrada antes de
substituir o binário. Nenhum binário em execução foi sobrescrito.

## Evidência da sessão final

Sessão: `runs/live-XXN5ONdf`, dentro da instalação de teste acima. Registros com
`simulated: false` do início ao fim. **1045 amostras**, ao longo de cerca de 215 s:

| Estado | Amostras |
|---|---:|
| LIVE | 528 |
| MAP | 317 |
| PAUSED | 18 |
| WAITING | 150 |
| DISCONNECTED | 32 |

- Energia: 1499/1499; a variação por dano não foi testada.
- Mísseis: 230 → 228, capacidade 230.
- Super mísseis: 50 → 49, capacidade 50.
- Power bombs: 50 → 49, capacidade 50.
- Movimento: x 1152–1261, y 1084–1212; Crateria, sala `91F8`.
- Mapa interno reconhecido pelo modo 15, retornando a gameplay no modo 8.
- `PAUSE_TOGGLE` no RetroArch produz PAUSED com valores preservados; retomada
  retorna PLAYING/LIVE. Esses comandos são do teste, não do coletor de memória.
- Ao encerrar RetroArch, o companion registra DISCONNECTED com `values: {}`.
  Não fica mostrando os valores anteriores.
- Mediana de duração da coleta válida: 74 ms nesta sessão instrumentada.
  Não representa benchmark de FPS ou garantia de latência.

O save importado tem controles remapeados: o disparo é B. Isso foi conferido
lendo `ShotBinding` em `$09B2`, e os tiros foram enviados como entrada normal.
O utilitário `tools/rocknix/send-test-keys.py` só envia botões quando o PID
informado é RetroArch e possui foco, liberando as teclas após cada ação.
A confirmação dos controles físicos pelo usuário permanece pendente.

## Telas, limpeza e limites

Companion em escala inteira 3×, 960×720 centralizado em DSI-1 1024×768.
RetroArch permanece em DSI-2 e com foco durante os comandos de entrada.
O launcher reserva `/run/lowerdeck.pid` com o PID do próprio painel, sem matar
um painel existente; a reserva foi removida ao terminar.

Sway foi ajustado apenas em memória. Mesmo EmulationStation PID 2007 antes e
depois, retângulo 2048×768, fullscreen global 2 e foco restaurados. Nenhum
RetroArch ou companion ficou aberto, nem serviço do frontend foi parado.

O comando UDP QUIT não encerrou imediatamente o processo neste build. O teste
encerrou somente seu RetroArch por SIGTERM; o launcher tem limite de espera e
limpeza dos próprios processos. Não alegar validação do atalho físico de saída.
O teste está com áudio desativado; áudio não foi validado nesta etapa.

Ainda falta integrar o fluxo normal de abrir um jogo de SNES, testar dano/recarga,
transições entre salas, suspensão, áudio e comportamento físico dos controles.
Mario, Fusion e Zero Mission não tiveram gameplay validado neste teste do console.

## Reprodução da instalação de teste

O launcher está instalado e pode ser chamado pelo Port ou por SSH:

```sh
/storage/dual-screen-native-tests/native-94ba9595/scripts/test-console.sh --seconds 180
```

Sem `--seconds`, fica aberto até o jogo/painel encerrar. Usa a porta local 55367.
`--rom` e `--save` permitem indicar outras fontes, mas esta versão do launcher
aceita somente a ROM Super Metroid cujo SHA-1 está acima. É uma ferramenta
de teste para este aparelho, não um instalador de release.

Logs/snapshots locais: `local/device-tests/native-94ba9595/live-XXN5ONdf/`.
Resumo versionável: [JSON](rgdsplus-super-metroid-summary.json).
SHA-256 do executável: `eef4500112d0c06bf43f3b59d011c0878270c791637076e1920a92bc2b7215e9`.

- [Jogo na tela superior](rgdsplus-super-metroid-live-top.png)
- [Companion após consumo de munição](rgdsplus-super-metroid-live-bottom.png)
- [Mapa superior](rgdsplus-super-metroid-map-top.png)
- [Companion em MAP](rgdsplus-super-metroid-map-bottom.png)
- [Companion em PAUSED](rgdsplus-super-metroid-paused-bottom.png)
- [Companion desconectado](rgdsplus-super-metroid-disconnected-bottom.png)
