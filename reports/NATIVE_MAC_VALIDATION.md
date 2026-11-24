# Companion nativo no Mac — 21/11/2026

Primeira etapa funcional em C++17/SDL2. Compilação Release com AppleClang 21,
Mach-O ARM64, SDL2 local e nlohmann/json 3.11.3 incluído. Um único executável
faz coleta e desenho, sem processo Python no runtime. Não foi preciso instalar
novas ferramentas: RetroArch, core mGBA, CMake e SDL2 já estavam disponíveis.

## Verificação

- Build: `scripts/build-native-local.sh`.
- CTest: um executável com **36 verificações**, cobrindo protocolo inválido,
  truncamento, erros do core, ROM incompatível, menu, mapa, pausa, contadores
  inválidos, mudança de conteúdo/sala, timeout e interpretação little-endian.
  Fusion e Zero Mission exercitados com leitor simulado; FE8 não é carregado.
- Prévia SDL aberta no Mac, exportada e inspecionada: barras e fonte simples,
  sem assets externos. `--demo` fica marcado como simulação.
- Teste real: RetroArch 1.22.2 + mGBA, Fusion US AMTE com SHA1 conferido,
  cópia do save e replay BSV usados anteriormente. Sessão independente em
  `runs/native-NSSGccgk`, 3900 frames, companion limitado a 78 segundos.

## Resultado do teste real

379 amostras: 173 `LIVE`, 12 `MAP`, 5 `PAUSED`, 131 `WAITING` e 58
`DISCONNECTED` (incluindo inicialização e período após o RetroArch sair).

- Energia: 499/499. Não houve teste de dano/recarga nesta execução.
- Mísseis: **70 → 69 → 68 → 67**; máximo 70.
- Mapa e pausa mantiveram os valores lidos do core.
- Todas as amostras `WAITING`/`DISCONNECTED` estavam sem valores antigos.
  A última amostra foi `DISCONNECTED`.
- Mediana da coleta válida: 93 ms; maior duração válida: 102 ms. Esses valores
  são latência das consultas neste Mac, não benchmark de CPU ou do console.
- SHA256 do save de origem permaneceu idêntico antes/depois. O RetroArch recebeu
  somente a cópia da sessão; nenhuma configuração global foi usada pelo launcher.

Resumo verificável: [native-mac-summary.json](native-mac-summary.json).
Log completo e hashes do save ficam na sessão local, excluída do versionamento.
Capturas são exportações do framebuffer do próprio aplicativo, não mockups:

![Painel nativo durante gameplay](native-companion-live.png)

![Painel nativo durante o mapa](native-companion-map.png)

As capturas são da primeira amostra válida de cada estado, por isso a captura
LIVE mostra 70 mísseis; a sequência de disparos está registrada no JSONL.

Após o teste real houve apenas ajuste de inicialização SDL para portabilidade
(`SDL_SetMainReady`) e simplificação do rodapé para `READ ONLY`. O build final,
CTest e prévia SDL foram conferidos novamente. As capturas acima preservam a
versão observada durante o teste real.

## Limites e continuação

A base local e o launcher do Mac estão funcionando. Windows, Linux ARM64 e
console ainda não foram compilados/testados nesta migração. Os wrappers/pacotes
antigos não instalam este novo executável. Ainda é necessário migrar a integração
Sway/iluminação/lowerdeck e validar fisicamente as duas telas.

Zero Mission teve teste simulado, sem gameplay real novo. SNES ainda exige core,
ROM identificada, perfil e validação. Não foi criado editor de assets; interface
com PNGs/layout JSON é uma etapa futura. UDP continua sem snapshot atômico.
