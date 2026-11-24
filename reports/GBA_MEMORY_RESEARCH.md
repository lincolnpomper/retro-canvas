# Pesquisa: documentação de memória de jogos de GBA

Consulta: 30/10/2026. Levantamento inicial, não um censo de toda a biblioteca.
Não foram criados perfis nem testados novos jogos nesta pesquisa.

## Contagens e seus significados

- **13 títulos distintos confirmados nesta amostra** com mapas de RAM ou projetos
  de engenharia reversa que documentam estruturas e organização de memória.
  Versões Ruby/Sapphire e FireRed/LeafGreen contam como títulos separados;
  regiões, revisões e forks não contam como títulos extras.
- **779 entradas com conquistas**, de 2177 registros GBA na lista consultada
  do RetroAchievements. Conquistas avaliam memória do jogo: isso evidencia uma
  fonte muito maior de endereços identificados. Não é uma contagem auditada de
  títulos comerciais únicos, de mapas completos, nem de perfis prontos para HUD.
- Não foi encontrada contagem consolidada dos jogos que já têm exatamente
  vida/inventário/posição e regras de validade documentados como precisamos.
  Checar individualmente as notas e versões continua necessário.

Lista RA: https://retroachievements.org/system/5-game-boy-advance/games
Funcionamento: https://docs.retroachievements.org/general/how-ra-works.html
Notas de memória: https://docs.retroachievements.org/guidelines/content/code-notes.html

## Amostra confirmada (13 títulos)

| Títulos | Quantidade | Evidência |
|---|---:|---|
| Metroid Fusion; Metroid Zero Mission | 2 | https://labk.org/maps/ — RAM maps, estruturas e enums para ambos |
| Castlevania: Aria of Sorrow | 1 | https://datacrystal.tcrf.net/wiki/Castlevania%3A_Aria_of_Sorrow/RAM_map |
| Castlevania: Circle of the Moon | 1 | https://datacrystal.tcrf.net/wiki/Castlevania%3A_Circle_of_the_Moon/RAM_map — HP/MP, inventário, mapa |
| Castlevania: Harmony of Dissonance | 1 | https://datacrystal.tcrf.net/wiki/Castlevania%3A_Harmony_of_Dissonance/RAM_map — HP/MP, ouro, inventário, mapa |
| Pokémon Ruby; Pokémon Sapphire | 2 | https://github.com/pret/pokeruby — sym_ewram.txt, estruturas e versão/hash |
| Pokémon Emerald | 1 | https://github.com/pret/pokeemerald — sym_ewram.txt, src/pokemon.c, include/pokemon.h |
| Pokémon FireRed; Pokémon LeafGreen | 2 | https://github.com/pret/pokefirered — sym_ewram.txt, estruturas e hashes por versão |
| The Legend of Zelda: The Minish Cap | 1 | https://github.com/zeldaret/tmc — estruturas e código, incluindo include/save.h |
| Wario Land 4 | 1 | https://datacrystal.tcrf.net/wiki/Wario_Land_4/RAM_map — pontuação, moedas, posição, estados |
| Fire Emblem: The Sacred Stones | 1 | https://github.com/FireEmblemUniverse/fireemblem8u — ldscript.txt e include/bmunit.h |

## Aplicação ao projeto

RAM map pronto é a fonte mais direta. Decompilações permitem derivar o
significado de endereços cruzando linker/símbolos e estruturas, como no Fusion;
podem exigir build e análise adicional, não significam importação automática.
Code Notes do RetroAchievements podem ampliar muito a cobertura, mas devem
ser inspecionadas jogo a jogo. Endereçamento lógico do RA não deve ser tratado
automaticamente como endereço absoluto do GBA. Dados podem envolver ponteiros,
bits, transformações ou blocos codificados, além de diferenças entre ROMs.

O cenário favorece um sistema de perfis extensível. A pesquisa sustenta que
não precisamos descobrir tudo do zero, mas não prova suporte imediato a 779
jogos ou disponibilidade de todos os campos desejados.
