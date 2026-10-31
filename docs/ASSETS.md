# Quadra: assets

Tudo que o jogo mostra ou toca sai de gerador versionado neste repositório,
com semente fixa. Nada baixado. O `Content/` é gerado pelo `preparar.ps1` e
fica fora do git. Como e por quê: `DESIGN.md` seção 17.

## Gerados hoje

| Asset | Gerador | Observação |
|---|---|---|
| `M_Chao` (chão com grade de 8 m e mapas) | `Ferramentas/criar_conteudo.py` | grade antisserrilhada medida em pixels; molha e pega neve |
| `M_Solido` (cor por instância) | `Ferramentas/criar_conteudo.py` | peças sólidas dos prédios, telhados, postes; molha e pega neve |
| `M_Vertice` (cor por vértice) | `Ferramentas/criar_conteudo.py` | estradas, pontes, prévias e a casca das árvores |
| `M_Terreno` (relevo) | `Ferramentas/criar_conteudo.py` | cor por vértice calculada em C++, manchas, mapa no chão; molha e pega neve |
| `M_Agua` (rios e lagos) | `Ferramentas/criar_conteudo.py` | cor por profundidade, ondas, espuma |
| `M_Predio` (corpo dos prédios) | `Ferramentas/criar_conteudo.py` | grade de janelas pela posição no mundo, interior mapping, luz de noite por instância, vidro liso |
| `M_Lampada`, `M_PocaDeLuz` | `Ferramentas/criar_conteudo.py` | cabeça do poste e a mancha de luz somada no asfalto |
| `M_Folha` | `Ferramentas/criar_conteudo.py` | recorte pela textura, dois lados, tom por instância |
| `M_Animado` (veículos e pedestres) | `Ferramentas/criar_conteudo.py` | WPO pela textura de animação, cores por instância, faróis e lanternas de noite |
| `M_Precipitacao` (chuva e neve) | `Ferramentas/criar_conteudo.py` | queda, inclinação e balanço no material |
| `MPC_Quadra` (Noite, Chuva, Neve) | `Ferramentas/criar_conteudo.py` | o C++ muda a cada quadro |
| `T_Folhas` (atlas: tufo, copa redonda, copa em cone, folha de palmeira) | `Ferramentas/gerar_texturas.py` | PNG em Python puro, 2048 x 512 |
| `T_VatVazia` | `Ferramentas/gerar_texturas.py` | padrão do `M_Animado` (a do jogo é feita em tempo de jogo) |
| Prédios (34 estilos) | `FBuildingGrammar` (C++, `visual.json` `formas`) | peças instanciadas por pedaço; prismas de telhado pelo `FQuadraMeshBuilder`; o M14 trouxe cabana, mansão (com piscina, gramado, deque e muro), conjunto habitacional (blocos com caixa de escada) e arranha-céu (pódio, torre em degraus, coroa e antena); o M15 trouxe os prédios públicos com cara própria (`formas.estilos_publicos`: usina a gás com chaminé e tanques, usina a carvão com duas chaminés listradas e o monte de carvão, fileiras de painéis solares, duas torres eólicas, tanques de esgoto, hospital com cruz e heliponto, aterro em camadas com balança, parque com caminhos, lago e copas, praça com chafariz e bancos) e o posto de gasolina (cobertura, bombas, loja e totem); o comércio novo usa os estilos da loja, do mercado e do shopping; o M16 trouxe a garagem de ônibus (pátio com ônibus, galpão em dentes de serra e portões); o M17, a escola (prédio em L, quadra pintada e mastro), a faculdade (pórtico de colunas, escadaria e alas), a universidade (prédios em volta de um gramado e a torre do relógio) e o cemitério (muro, fileiras de túmulos e a capela); as privadas usam os mesmos estilos com outra cor; o M18, a prefeitura (bloco simétrico, colunas, escadaria, torre com relógio e bandeira), o banco (base clara, corpo de vidro, faixa da marca e porta giratória) e o quartel (muro, pátio de formatura com mastro, alojamentos e guarita); o tribunal usa o estilo da faculdade |
| Árvores (4 espécies, 3 variações, 3 LODs) | `FTreeGenerator` + `QuadraTreeMesh` (C++, `visual.json` `arvores`) | malhas em tempo de jogo, HISM |
| Veículos (carro em 4 carrocerias, moto, caminhão, ônibus) e texturas de animação | `QuadraAgentMeshes` (C++, `visual.json` `veiculos`) | 16 quadros de roda |
| Pedestres (8 aparências) e texturas de animação | `QuadraAgentMeshes` (C++, `visual.json` `pedestres`) | 16 quadros de passo |
| Postes de rua | `AQuadraRoadRenderer` (C++, `visual.json` `estradas`) | caixas instanciadas; fora do anel da rotatória |
| `M_Sinal` (luz do semáforo) | `Ferramentas/criar_conteudo.py` | emissivo pela cor da instância (vermelho, amarelo, verde) (M13) |
| Semáforos e placas de pare e de preferência | `AQuadraRoadRenderer` (C++) | poste e caixa por aproximação, com uma luz que troca de cor; placas em caixas instanciadas (M13) |
| Marcações da pista (linha do meio, tracejado entre faixas, setas da mão única, canteiro com meio-fio, faixa de pedestres) | `QuadraRoadMesh` (C++, `visual.json` `estradas`) | na mesma malha da estrada; o calçadão não tem faixa de rolamento (M13) |
| Rotatória (anel, meio-fio, ilha de grama) | `QuadraRoadMesh` + `RoadJunction` (C++, `estradas.json` `raio_rotatoria_m`) | disco em anéis que acompanha o chão (M13) |
| Veículos de serviço (ambulância, viatura, caminhão de lixo, bombeiro) | `QuadraAgentMeshes` (C++, `visual.json` `veiculos`, `servico: true`) | forma de carro ou de caminhão com as duas cores do serviço; sorteado só para viagem de serviço (M13) |
| Relevo, rios e lagos | `FTerrain` (C++, `Data/terreno.json`) | um mapa por semente |
| Mapa `Cidade` (mundo vazio) | `Ferramentas/criar_conteudo.py` | tudo nele é montado em C++ |
| Sons de ação (`S_Clique`, `S_Construir`, `S_Demolir`, `S_Recusado`, `S_Marco`) e `S_Trovao` | `Ferramentas/gerar_sons.py` | WAV mono 48 kHz sintetizado em Python puro |
| Camadas de ambiente (`S_Ambiente` cidade, `A_Industria`, `A_Natureza`, `A_Noite`, `A_Chuva`, `A_Vento`) | `Ferramentas/gerar_sons.py` | laços de 24 s sem emenda |
| Música (8 faixas) | `Ferramentas/gerar_musica.py` (`Data/musica.json`) | composta e sintetizada por semente; laço sem emenda; refeita só quando a receita muda |
| Pedágio e condomínio (M18) | `AQuadraCivicRenderer` (cubos do motor, cor por instância, `visual.json` `civico`) | cabine: cobertura na largura da via com faixas amarelas, pilares, ilha com guarita de vidro e uma cancela por sentido; condomínio: muro em pedaços com capa, pilar nos cantos e os dois pilares da portaria onde a rua entra |
| Ponto de ônibus (M16) | `AQuadraTransitRenderer` (cubos do motor, cor por instância) | abrigo com teto, faixa e placa da cor da primeira linha, painel, pés, banco e poste; ônibus de linha e o parado no ponto usam a forma "onibus" do `visual.json` com a cor da linha (`onibus.cores_linhas`) |
| Ícones da barra de construção (78) | `Ferramentas/desenhar_icones_jogo.py` (Pillow) | traço único, 96 px; 21 novos no M13 (vias, trânsito, bairro), o do escritório no M14, 12 de prédios públicos no M15 (usinas, esgoto, hospital, cadeia, aterro, reciclagem, parque, praça, correios, biblioteca), 3 do ônibus no M16 (ponto, linha, garagem), 6 da educação no M17 (menu, escolas de cada etapa, cemitério), 7 no M18 (menu Governo, prefeitura, banco, quartel, tribunal, pedágio, condomínio) |
| Tabela de textos dos JSON | `Ferramentas/textos_dos_dados.py` | `Content/Localization/QuadraDados.csv` |
| Denoiser da foto Ultra | plugin OpenImageDenoise da própria engine (Intel, Apache 2.0) | nada baixado; vem com a Unreal |

Malhas básicas da engine (`/Engine/BasicShapes`: cubo, cilindro, plano)
continuam como peças das instâncias, referenciadas, não copiadas. Fontes: as
da engine. Trocar qualquer um destes por um asset de fora é preencher a vaga
dele no `Data/assets.json`.

## Abaixo da qualidade possível, por prioridade

1. **Foto em path tracing** com 128 amostras ainda deixa um pouco de ruído
   fino nas sombras de céu mesmo com o denoiser; mais amostras no
   `graficos.json` resolvem, ao custo de mais segundos parado.
2. **Árvores de longe** são dois cartões cruzados e um deitado: de cima
   leem bem como copa; muito rasante, aparecem os cartões.
3. **Interior das janelas** é uma sala vazia em cinco tons (sem móveis,
   pessoas ou cortinas).
4. **Pedestres** são caixas articuladas, sem rosto; servem a partir de uns
   10 m de distância.
5. **Chão sem textura:** cor por vértice a cada 8 m e manchas; de perto não
   mostra grama, pedra ou areia.
6. **Água opaca** em degraus finos entre células de rio que desce.
7. **Música** de oito faixas curtas (40 a 60 s) que repetem duas vezes cada;
   sintetizador simples, sem mixagem estéreo.
8. **Ícones simples** de traço único; bons até 32 px.
9. **Fonte CJK** (desde o M6): o DroidSansFallback tem um peso só e desenha o
   kanji japonês com a forma chinesa.

## Planejados

Nada novo de asset planejado; o M12 é fechamento (save, otimização, dívida).
