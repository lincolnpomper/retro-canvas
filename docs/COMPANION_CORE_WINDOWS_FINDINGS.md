# Investigação de pipes privados no Windows — 2026-12-04

## Resultado

O transporte por stdin/stdout **não passou no teste realizado** com nenhum dos dois executáveis e cores abaixo: jogos carregaram, mas nenhum comando enviado gerou resposta observável; SCREENSHOT não gerou PNG e QUIT não encerrou os processos no prazo. Isso é uma falha observada do procedimento de teste, não prova de que esses builds não possam suportar stdin com outra configuração ou mecanismo de criação de processo. Não alterar o guard de UDP nem declarar compatibilidade com base nestes resultados. Não houve implementação.

## Ambiente e binários

- Windows 11 Pro x64, build 26300. RetroArch configurado no Retro Canvas: `C:\Games\RetroArch\retroarch.exe`, versão reportada no log 1.22.2, Git `a741ae4`, compilado 2026-11-29, SHA-256 `8819f424b8126485efa52dadbccb6cb1048fda92a97ee6a7d38b7f33b356ef78`. O número de versão sozinho não distingue esta compilação mais recente da estável anterior.
- Comparação adicional: pacote estável já existente em uma pasta temporária, extraído para outra pasta temporária, sem substituir a instalação: 1.22.2 Git `69a4f0e`, compilado 2025-11-20, SHA-256 do executável `81c11b6f24932bf7918f05eee8928035bff3887335fd2a081507c75e9d94d06a`. A comparação é uma cópia isolada do pacote existente, não a instalação configurada.
- Cores em `C:\Games\RetroArch\cores`, usados diretamente sem atualização ou substituição. `retro_get_system_info` das DLLs reporta mGBA `0.11-dev c758314`, SHA-256 `32e20ed462bf74c3ed0fa32bdaf2943b39c105cfb12fa9d59b0b574803fa1af1`, e Snes9x `1.63 5a40cd5`, SHA-256 `fb2599176471e2333c19024d15537aebe432d23da3d003ae451caa2eeb24074a`. Os arquivos info reportam versões de exibição antigas (`0.10-dev` e `1.61`), que não identificam as versões efetivas das DLLs.
- ROMs configuradas: Metroid Fusion (GBA), SHA-256 `a56ce3d7f8f3f4f4d0468d421fff5dd3ee3aec99a58244377e43aae769dc3fe8`; Super Mario World (SNES), SHA-256 `0838e531fe22c077528febe14cb3ff7c492f1f5fa8de354192bdff7137c27f5b`, CRC32 `b19ed489` reportado pelo core. Hashes das fontes e cópias coincidiram antes/depois. Nenhum save original foi fornecido; logs reportam que o carregamento da SRAM foi ignorado.

## Método e resultados

Um processo Node iniciou cada RetroArch com `--verbose`, `--config`, `--save`, `-L` e uma cópia da ROM, em diretório temporário, com `stdio: ['pipe','pipe','pipe']`. O pai conservou stdin, stdout e stderr separados. Configuração temporária: `stdin_cmd_enable = "true"`, `network_cmd_enable = "false"`, diretórios próprios para save, state, system e screenshot, e `config_save_on_exit = "false"`. Para a cópia estável foram também desabilitados overrides, remaps, shaders automáticos e histórico, e configurado diretório temporário de configuração. O teste não auditou todos os handles herdados nem confirmou independentemente que a configuração stdin efetiva foi aplicada; não estabelece uma implementação de broker segura.

Após 9 segundos, `netstat -ano -p udp` não mostrou endpoint UDP associado ao PID vivo em cada caso. É uma observação pontual, não prova de ausência de sockets durante toda a sessão. Os logs indicam carregamento dos dois cores e conteúdos e diretórios temporários de save/state/system. A captura procurou arquivos na pasta temporária.

| Executável | Core | GET_STATUS / leitura | SCREENSHOT | QUIT | UDP no instante da consulta |
|---|---|---|---|---|---|
| Instalado `a741ae4` | mGBA | Nenhuma resposta em stdout para GET_STATUS ou `READ_CORE_MEMORY 080000a0 32` | Nenhum PNG | Não saiu em 6 s; processo de teste terminado | Nenhum endpoint encontrado |
| Instalado `a741ae4` | Snes9x | Nenhuma resposta em stdout para GET_STATUS, `READ_CORE_RAM 0 16` ou `READ_CORE_MEMORY 808000 16` | Nenhum PNG | Não saiu em 6 s; processo de teste terminado | Nenhum endpoint encontrado |
| Cópia estável `69a4f0e` | mGBA | Nenhuma resposta em stdout para GET_STATUS ou `READ_CORE_MEMORY 080000a0 32` | Nenhum PNG | Não saiu em 6 s; processo de teste terminado | Nenhum endpoint encontrado |
| Cópia estável `69a4f0e` | Snes9x | Nenhuma resposta em stdout para GET_STATUS, `READ_CORE_RAM 0 16` ou `READ_CORE_MEMORY 808000 16` | Nenhum PNG | Não saiu em 6 s; processo de teste terminado | Nenhum endpoint encontrado |

Comandos terminados em newline; esperas de 2 s por status/leitura, 4 s por screenshot e 6 s por QUIT. stderr recebeu logs normais, mas stdout ficou vazio. Não foi demonstrado que os comandos chegaram ao parser, nem que a causa esteja no RetroArch, na configuração, na herança dos handles ou no procedimento. Uma tentativa anterior com `--state` falhou por opção inválida; outra, com apenas o executável estável fora do pacote, falhou ao iniciar por dependência ausente (código `0xc0000135`). Ambas foram descartadas como evidência do transporte.

Os arquivos de evidência locais das quatro sessões, inclusive logs e resultados brutos, estão em `%TEMP%\rc-pipe-investigation-jVuF4R` e `%TEMP%\rc-pipe-investigation-LnUpx2`; são temporários e não foram copiados para o pendrive por conterem cópias das ROMs. Nenhum teste de valores em jogo, modo sem conteúdo, saída fragmentada, concorrência, painel, troca de core/conteúdo ou leitura de save original foi realizado. O áudio foi desativado para as sessões de teste; o log da cópia estável também registrou falha na inicialização do áudio, sem diagnóstico sobre a instalação normal ou o Windows.

### Limitação de isolamento e efeito colateral

Nas duas primeiras sessões, com o executável instalado, os padrões do próprio RetroArch ainda encontraram configurações de core/remap/shader e playlists na instalação. O log indica gravação do histórico `C:\Games\RetroArch\playlists\builtin\content_history.lpl` e caches de shader. Portanto essas sessões **não foram inteiramente isoladas**, embora ROM, save, state e system estivessem em caminhos temporários e nenhum save original tenha sido informado. Não houve tentativa de reverter o histórico ou cache, pois seu estado anterior não foi registrado. A cópia estável posterior foi executada com overrides e histórico desativados e com caminhos temporários.

## Interpretação e próximos passos

A falha do teste impede afirmar viabilidade de pipes no Windows; exige investigar configuração efetiva e diferenças de handles/processo no build distribuído, com controle positivo e isolamento completo, antes de nova conclusão. Verificar também framing, saída não protocolar, captura, encerramento limpo e ausência de exposição UDP durante todo o ciclo. O fato de o código-fonte conter leitura de pipe não demonstra que esta configuração real funcione.

O modelo de confiança é de uso normal de homebrew: uma sessão iniciada pelo Retro Canvas pode confiar na ROM verificada e no core selecionado, vinculados ao processo e canal. Isso não garante detecção de troca posterior pelo menu; mudanças de conteúdo ou core sem notificação confiável exigem reiniciar a sessão. A anexação direta deve ser tratada separadamente, com evidência mais fraca. Estes resultados não atualizam a matriz de suporte nem autorizam substituir o guard de loopback.
