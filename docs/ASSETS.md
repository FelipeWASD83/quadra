# Quadra: assets

Tudo que o jogo mostra ou toca sai de gerador versionado neste repositório,
com semente fixa. Nada baixado. O `Content/` é gerado pelo `preparar.ps1` e
fica fora do git. Como e por quê: `DESIGN.md` seção 17.

## Gerados hoje

| Asset | Gerador | Observação |
|---|---|---|
| `M_Chao` (chão com grade de 8 m e mapas) | `Ferramentas/criar_conteudo.py` | grade antisserrilhada medida em pixels |
| `M_Solido` (cor por instância) | `Ferramentas/criar_conteudo.py` | prédios, carros, cursor |
| `M_Vertice` (cor por vértice) | `Ferramentas/criar_conteudo.py` | estradas, pontes, pilares e prévias |
| `M_Terreno` (relevo) | `Ferramentas/criar_conteudo.py` | cor por vértice calculada em C++ (paleta `terreno` do `visual.json`), grade de 8 m, manchas de poucos metros, mapa no chão |
| `M_Agua` (rios e lagos) | `Ferramentas/criar_conteudo.py` | opaca; cor por profundidade, ondas na normal pelo tempo, espuma no raso |
| Relevo, rios e lagos | `FTerrain` (C++, `Data/terreno.json`) | um mapa por semente; malha por pedaço montada em tempo de jogo |
| Mapa `Cidade` (mundo vazio) | `Ferramentas/criar_conteudo.py` | tudo nele é montado em C++ |
| Sons `S_Clique`, `S_Construir`, `S_Demolir`, `S_Recusado`, `S_Marco`, `S_Ambiente` | `Ferramentas/gerar_sons.py` (importados pelo `criar_conteudo.py`) | WAV mono 48 kHz sintetizado em Python puro |
| Ícones da barra de construção (21) | `Ferramentas/desenhar_icones_jogo.py` (Pillow) | traço único, 96 px, tingidos pelo Slate |
| Tabela de textos dos JSON | `Ferramentas/textos_dos_dados.py` | `Content/Localization/QuadraDados.csv` |
| Ícone do atalho (não existe) | | o Quadra roda pelo `jogar.bat`, sem atalho |

Malhas: por enquanto as básicas da engine (`/Engine/BasicShapes`),
referenciadas, não copiadas. Fontes: as da engine (Roboto, DroidSansMono,
DroidSansFallback), sem baixar nada.

## Abaixo da qualidade possível, por prioridade

1. **Água opaca e em degraus:** um quadrado por célula no nível dela, sem
   transparência nem reflexo de verdade; rio que desce mostra um degrau fino
   entre células. Água translúcida com profundidade e malha contínua no M11.
2. **Chão sem textura:** a cor por vértice a cada 8 m e manchas de material
   não mostram grama, pedra ou areia de perto. Detalhe procedural no M11.
3. **Prédios e carros são caixas** de cor sólida. Vira gramática de formas e
   carrocerias paramétricas no M11.
4. **Sons placeholder** curtos e sem variação (o mesmo clique sempre, um
   ambiente só). Camadas e música no M11.
5. **Ícones simples** de traço único, sem variação de tamanho; bons até 32 px.
6. **Fonte CJK** (a partir do M6): o DroidSansFallback tem um peso só (negrito
   sai regular) e desenha o kanji japonês com a forma chinesa. Trocar por uma
   fonte própria para cada idioma pediria baixar fonte, o que só acontece com o
   sim dele.

## Planejados

Prédios,
veículos, pedestres com VAT, árvores, céu, clima, sons em camadas e música
(M11). Cada um entra nesta tabela com o gerador quando existir.
