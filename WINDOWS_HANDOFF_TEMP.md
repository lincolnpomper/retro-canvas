# Continuação temporária: Command Center para Windows

Este arquivo é um ponto de passagem para continuar o trabalho no computador com Windows. Pode ser removido depois que deixar de ser necessário.

## Objetivo

Implementar completamente o **Retro Canvas Command Center para Windows 11**, com interface nativa, instalador e aparência e comportamento equivalentes aos do aplicativo macOS. O aplicativo deve ser fácil de instalar e usar por designers e artistas, sem exigir Python, ambiente de desenvolvimento ou configuração manual de runtime para o usuário final. O CLI e os recursos necessários devem ser distribuídos com o app.

O usuário autorizou seguir desde a preparação e os testes iniciais até a implementação e validação da versão Windows. Use ferramentas e diálogos nativos do Windows e priorize um instalador e binários de tamanho razoável. C# com WinUI 3 ou C++ com Windows App SDK são opções a avaliar conforme as ferramentas disponíveis; escolha justificando os requisitos de distribuição e a experiência nativa. Não suponha que todo o código Swift possa ser compilado no Windows.

## Primeiro: conhecer e preparar o ambiente

1. Leia as instruções do repositório e confira o estado do Git. Identifique o Windows SDK, Visual Studio/Build Tools, compiladores, CMake, ferramentas de empacotamento e demais dependências disponíveis. Confira também as capacidades de interface e automação disponíveis para inspecionar o aplicativo e testar a interface.
2. Compile e teste cedo o núcleo C++ e o CLI no Windows, com os recursos mínimos necessários para o Workshop. Resolva ou registre limitações específicas da plataforma; não suponha que os comandos implementados no Mac já funcionem no Windows. `src/cli/main.cpp` e `src/cli/process.cpp` contêm condicionais de plataforma, e há operações ainda indisponíveis no Windows.
3. Faça uma pequena validação da tecnologia escolhida para a interface, dos diálogos nativos e do empacotamento. Em seguida implemente o app completo, integrando o CLI e as capacidades compartilhadas. Execute os testes apropriados, gere o instalador e valide o funcionamento possível na máquina Windows. Informe claramente qualquer cenário que dependa de ROM, RetroArch, console ou outra condição indisponível.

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
