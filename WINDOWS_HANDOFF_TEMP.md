# Continuação temporária: Command Center para Windows

Este arquivo é um ponto de passagem para continuar o trabalho no computador com Windows. Pode ser removido depois que deixar de ser necessário.

O acompanhamento atualizado de progresso e comparação com o Mac está em [command-center/WINDOWS_PROGRESS.md](command-center/WINDOWS_PROGRESS.md).

## Atualização feita no Mac — 30/11/2026

O usuário quer continuar a implementação e a validação do Windows no próprio ambiente Windows. Antes de começar, confira o estado do Git e confirme que as alterações descritas abaixo chegaram a essa máquina; elas estavam locais no Mac após esta revisão.

Para reduzir o impacto do trabalho Windows no Mac e no console:

- O carregamento de perfis e as regras compartilhadas de identificação e leitura de memória de GBA/SNES voltaram ao comportamento anterior. Os blocos `runtime` foram removidos dos perfis, assim como o adaptador de perfis antigos. Os campos `windows_retroarch_session` dos três jogos GBA foram mantidos.
- A sessão experimental Windows continua verificando a ROM e aceitando `GET_STATUS` sem CRC apenas nessa sessão verificada. O intervalo entre requisições UDP específico do Windows também foi preservado. O painel inclui os arquivos dessa verificação somente no build Windows.
- A sessão Windows agora informa falha se o outro processo não encerrar corretamente, inclusive após o prazo de cinco segundos. Confira esse comportamento com RetroArch e painel reais, inclusive o fechamento normal e a preservação do save copiado.
- O script `scripts/build-macos.sh` foi corrigido para funcionar com o Bash do macOS. O build padrão passou; em um build separado, os 33 testes do Mac passaram. O usuário também abriu o Command Center, executou um jogo e confirmou que o Canvas funcionou. Isso não valida todos os jogos, o RG DS Plus ou o Windows.

**Próximo passo no Windows:** compile novamente o núcleo/CLI/painel com MSYS2 UCRT64 e a interface WinUI com MSVC; execute os testes de ambos e faça uma sessão GBA real, verificando identidade, dados, encerramento e preservação do save original. Os resultados Windows anteriores a essa alteração são históricos. Os comandos e dependências estão em [command-center/windows/README.md](command-center/windows/README.md); a matriz e as pendências estão em [command-center/WINDOWS_PROGRESS.md](command-center/WINDOWS_PROGRESS.md).

Ao evoluir o Windows, prefira manter a lógica específica da plataforma isolada e preservar os caminhos compartilhados usados no Mac e no console. Quando uma mudança compartilhada for necessária, valide os impactos e registre os testes correspondentes.

## Objetivo

Desenvolver o **Retro Canvas Command Center para Windows 11** nas fases abaixo, com interface nativa e aparência e comportamento equivalentes aos do aplicativo macOS. O aplicativo deve ser fácil de instalar e usar por designers e artistas, sem exigir Python, ambiente de desenvolvimento ou configuração manual de runtime para o usuário final. O CLI e os recursos necessários devem ser distribuídos com o app.

O usuário autorizou seguir desde a preparação e os testes iniciais até a implementação e validação da versão Windows. Use C++ também na interface, ferramentas e diálogos nativos do Windows e priorize binários de tamanho razoável. Avalie o Windows App SDK em C++ considerando distribuição e experiência nativa. O alvo inicial de distribuição é um instalador `.exe` para download nas releases do GitHub, que inclua ou instale automaticamente as dependências necessárias. Escolha a ferramenta de instalação mais prática disponível e documente assinatura, instalação e desinstalação; não é necessário produzir MSIX nesta etapa. Não suponha que todo o código Swift possa ser compilado no Windows.

## Primeiro: conhecer e preparar o ambiente

1. Leia as instruções do repositório e confira o estado do Git. Identifique o Windows SDK, Visual Studio/Build Tools, compiladores, CMake, ferramentas de empacotamento e demais dependências disponíveis. Confira também as capacidades de interface e automação disponíveis para inspecionar o aplicativo e testar a interface.
2. Compile e teste cedo o núcleo C++ e o CLI no Windows, com os recursos mínimos necessários para o Workshop. Resolva ou registre limitações específicas da plataforma; não suponha que os comandos implementados no Mac já funcionem no Windows. `src/cli/main.cpp` e `src/cli/process.cpp` contêm condicionais de plataforma, e há operações ainda indisponíveis no Windows.
3. Faça uma pequena validação da tecnologia escolhida para a interface, dos diálogos nativos e do empacotamento. Prossiga pelas fases abaixo e informe claramente qualquer cenário que dependa de ROM, RetroArch, console ou outra condição indisponível.

## Fases e critérios de aceite

1. **Núcleo e CLI:** compilar e testar no Windows o núcleo, o CLI e os recursos mínimos do Workshop; registrar operações ainda indisponíveis e seus impedimentos.
2. **Protótipo da interface:** demonstrar uma janela nativa, diálogo de arquivo, renderização das ilustrações e empacotamento inicial; justificar a tecnologia escolhida e verificar suas dependências de distribuição.
3. **Integração e fluxos principais:** implementar e testar lista de jogos e Workshop, validação automática, configuração e atualização segura do workspace, seleção e validação de ROM, sessão isolada e gerenciamento seguro de arquivos e sessões. Preservar os contratos e a experiência visual do Mac, adaptados ao Windows.
4. **Distribuição e validação:** gerar o instalador `.exe`, verificar instalação, inicialização, recursos incluídos e desinstalação, executar os testes apropriados e documentar compilação, instalação e limitações observadas. Registrar separadamente os cenários que não puderem ser validados por falta de recursos externos.

Priorize os fluxos principais da fase 3. Mantenha uma matriz de funcionalidades Windows com os estados **suportado**, **indisponível** ou **pendente**, incluindo evidência ou motivo. Capturas, integração com console e ferramentas de desenvolvimento devem ser implementadas e testadas conforme sua viabilidade, com estado claro na interface e na documentação; não devem impedir a entrega dos fluxos principais quando dependerem de condições indisponíveis.

## Referências existentes

- `command-center/macos/Sources/RetroCanvasCommandCenter.swift` e os demais arquivos em `command-center/macos/Sources/`: interface e comportamento atuais. Leia-os para reproduzir os fluxos e a aparência, adaptando-os às convenções do Windows.
- `command-center/README.md`: visão geral das funcionalidades e do fluxo do Mac. Considere o código atual quando a documentação estiver desatualizada.
- `command-center/shared/CONTRACTS.md`: formatos e contratos compartilhados; respeite a validação de ROM por hash, segurança das sessões e formatos de configurações existentes, adaptando caminhos à plataforma.
- `command-center/localization/en.json`: textos em inglês compartilhados. Reutilize o catálogo e acrescente chaves quando necessário; não use textos traduzidos como identificadores de protocolo.
- `command-center/artwork/`: SVGs vetoriais compartilhados para as ilustrações do canvas. Preserve a possibilidade de editar os arquivos e investigue a renderização no Windows.
- `command-center/prototype/`: protótipo visual interativo. O app Mac atual é a referência principal quando houver diferenças.
- `command-center/windows/`: local para o projeto Windows. O núcleo, CLI, perfis e recursos comuns continuam em seus diretórios compartilhados.

O usuário pode fornecer capturas de tela do Mac se forem necessárias para esclarecer detalhes visuais. Prossiga com as referências disponíveis e peça capturas apenas se realmente ajudarem a resolver uma dúvida visual.

## Comportamentos a preservar

- Lista de jogos, filtro por sistema, iniciais e ilustração do canvas; Workshop com dados simulados e apenas uma instância por vez, permitindo navegar entre jogos.
- Validação automática depois de alterações, usando monitoramento nativo de arquivos consolidado no Windows e debounce, sem varredura a cada segundo.
- Abrir arquivos no editor ou gerenciador padrão; configurações de diretórios; inicialização e atualização cuidadosa do workspace, com confirmação e backup dos arquivos afetados.
- Verificação de requisitos e avisos úteis; teste com jogo em sessão isolada; verificar a ROM pelo hash e pelo jogo selecionado antes de iniciar; lembrar ROM, save e escala por jogo; preservar os arquivos originais.
- Gerenciar sessões do jogo selecionado e mover apenas sessões escolhidas e inativas para a Lixeira do Windows; capturas conforme a disponibilidade real de uma sessão ou console; saída de comandos legível.
- Ferramentas para console e desenvolvedores quando implementadas e testadas no Windows. Quando um recurso ainda não estiver disponível, apresente seu estado de maneira clara e continue trabalhando na implementação.

O app gerencia um layout ativo por jogo. Temas múltiplos são uma ideia futura; não é necessário implementá-los agora. ROMs, BIOS, saves e gráficos extraídos de jogos não são distribuídos no repositório ou no instalador. Artistas serão creditados quando suas artes originais forem adicionadas.

Adapte detalhes nativos necessários ao Windows sem perder a organização visual e os fluxos do Mac. Evite depender de interpretações de mensagens humanas do CLI: use os contratos estruturados e amplie-os quando necessário. Documente as instruções de compilação, instalação e limitações verificadas.
