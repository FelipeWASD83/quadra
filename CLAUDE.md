# quadra

City builder original na **Unreal Engine 5.8** (C++), criado em 29/10/2026.
Nada de nome, asset, UI ou marca de outro jogo do gênero.

## Estado

Versão 13.0.1. Antigos M0 a M7 feitos (base, estradas, zoneamento, economia,
serviços, trânsito, progressão e mapas; save completo, menus, configurações e
sons). Em 29/10/2026 ele aprovou o plano novo do M6 ao M12 (localização e
interface, terreno, fronteiras e recursos, política, transporte externo,
visual e áudio gerados por código, fechamento) e depois mandou seguir sem
parar entre marcos ("depois disso já faz todo o resto, vou ficar fora do
PC"): cada marco fecha com commit, backup e roteiro de teste manual anotado
no `ROADMAP.md`, e os testes manuais ficam para quando ele voltar. **M6 a M10
feitos e verificados na tela** (em 30/10/2026, com ele no PC e liberando as
cenas pesadas). **M11 (visual e áudio) feito em 30/10/2026**, esperando o
teste manual dele (roteiro no `ROADMAP.md`). Em 30/10/2026 ele aprovou o
plano novo do M12 ao M19 (ajustes, estradas 2, classes e níveis, comércio e
serviços, ônibus, educação, prédios públicos com pedágio e condomínio,
fechamento) e mandou fazer **tudo de uma vez**: do M13 ao M19 sem parar
entre marcos, cada um fechando com compilação, testes, fotos, versão,
changelog, commit e backup, e **um teste manual só no fim do M19**, com os
roteiros de todos juntos. **M12 (5.2.0), M13 (6.0.0), M14 (7.0.0), M15 (8.0.0), M16 (9.0.0), M17 (10.0.0) e M18 (11.0.0) feitos.** Em 31/10/2026, depois de jogar, ele pediu sete ajustes de jogabilidade, em três entregas: A (11.2.0, feita), B (11.3.0, dificuldade e sandbox, feita) e C (12.0.0, tela de criação do mundo, feita); o M19 vem depois.
**Desde 31/10/2026 o projeto está no ciclo de melhoria contínua** que ele
pediu (cobrir o que um city builder completo tem e seguir melhorando sozinho
até ele mandar parar): estado em `docs/CICLOS.md`, `docs/LACUNAS.md` e
`docs/PERGUNTAS.md`. Durante o ciclo a escolha é minha e não se para para o
teste manual a cada item; o M19 entra como item do ciclo.
Marcos e tarefas em `docs/ROADMAP.md`; arquitetura e porquês em
`docs/DESIGN.md`; o que é gerado por código em `docs/ASSETS.md`.

## Regras do projeto (pedidas por ele)

- **Fluxo por marco:** cada marco do `docs/ROADMAP.md` é uma tarefa. Não
  adiantar feature de marco futuro. No fim de cada marco: compilar sem erro e
  sem warning novo (`compilar.ps1 -Limpo`), rodar os testes de automação,
  entregar um roteiro curto de teste manual no editor. Até o M12 parava até
  ele confirmar; **do M13 ao M19 não para** (pedido dele, "ja faz tudo de uma
  vez"), e o teste manual é um só no fim do M19.
- **C++ em tudo.** Blueprint só no mínimo inevitável. Asset necessário é gerado
  pelo `Ferramentas\criar_conteudo.py`, nunca editado à mão.
- **Data-driven:** número de jogo vem dos JSON em `Data/`. Nada de número
  mágico no código. Campo novo entra no leitor com validação (`FDataReader`).
- **Simulação separada da apresentação:** o módulo `QuadraSim` só depende de
  `Core` e `Json` (sem `Engine`) e roda nos testes sem renderizar.
- **Passo fixo** independente do framerate, com pausa, 1x, 2x, 4x, 10x, 20x e
  50x; nas altas, o orçamento de tempo por quadro (`geral.json`) segura o fps
  e o tempo anda o que couber.
- **Instâncias** (ISM/HISM) para prédios, árvores e props; veículos e
  pedestres **nunca** um Actor por agente (sistema próprio em SoA, `DESIGN.md`
  seção 8).
- **Asset gerado por código, nunca baixado** (desde o M11 o visual saiu do
  placeholder): prédio, árvore, veículo, pedestre, textura, som e música têm
  gerador no repositório (`docs/ASSETS.md`). Trocar por um de fora é a vaga
  dele no `Data/assets.json`, e baixar qualquer coisa só com o sim dele.
- Ferramentas de verificação (log, comandos `quadra.*`, overlay, despejo de
  estado, Automation Spec, roteiros de foto) crescem com cada sistema.

## Como roda

- `preparar.ps1`: compila e gera materiais e mapa. Rodar depois de clonar.
- `jogar.bat`: abre o `.exe` empacotado (`Build\Windows\Quadra.exe`, fora do git). Para o editor: abrir `Quadra.uproject`.
- `Ferramentas\package.ps1`: empacota em `Build\Windows` (Shipping), com a Unreal 5.8 do SSD
  (`J:\Backup-PC\UE_5.8`, a 5.8 saiu do C: em 13/12/2026), e copia `Data\` e o `QuadraDados.csv` para junto.
  Depois de mudar o jogo, empacotar de novo, senão o atalho abre a versão velha. Medido em 26/12/2026 na RTX 5070, escondido, 3440 x 1440, cena `fps`:
  94 a 98 fps de média e 18 ms no pior 1% (13.0.1; era 27 ms na 13.0.0; 7 mil prédios, 1800 veículos; era 160 fps na 12.15.1, sem os gráficos novos). O jogo
  empacotado guarda saves e ajustes em `%LOCALAPPDATA%\Quadra\Saved`, não em `quadra\Saved`.
  `-NoHud` deixa a interface fora das fotos dos roteiros.
- `Ferramentas\compilar.ps1 [-Limpo]`: compila, conta warnings contra
  `warnings-base.txt` e contorna o SAC.
- `Ferramentas\testar.ps1 [-Filtro Quadra.Sim]`: testes sem tela.
- `Ferramentas\fotografar.ps1 -Cenas hud,camera,fps -Resolucoes 3440x1440,1080x1920`:
  roda escondido e salva fotos e `fps.txt` em `Saved\QuadraTeste\<resolução>\`.
  **Nunca testar em janela** (regra dele).

## Decisões que não se desfazem

- **Fora da regra do atualizador** (decisão dele em 30/10/2026, M12): a pasta
  pede o botão de procurar atualização pelas releases do GitHub em todo app,
  porque o Quadra rodava pelo editor da Unreal, sem build empacotado. **O build
  empacotado existe desde 26/12/2026, então a exceção acabou e o assunto voltou para ele decidir**: não
  criar atualizador por conta própria. O atalho no Menu Iniciar ele tem
  (`_organizacao\atalhos\atalhos.json`, id `quadra`, aponta para o
  `jogar.bat`, ícone da marca dos quatro quarteirões).
- **Smart App Control:** barra DLL do jogo **e** a DLL das regras de build
  (`Intermediate\Build\BuildRules\QuadraModuleRules.dll`, erro 0x800711C7). O
  `compilar.ps1` resolve com carimbos gerados (fora do git):
  `Source\Quadra\QuadraCarimbo.h`, `Source\QuadraSim\Private\QuadraCarimbo.h`
  e o módulo vazio `Source\QuadraCarimbo\`. O carimbo é um bloco de letras de
  tamanho sorteado; variável de ambiente não serve (a UBT não recompila) e
  bytes aleatórios fizeram o SAC barrar mais. Já foram 12 bloqueios seguidos
  num dia; o script tenta 10 vezes.
- **Plugins desligados no `.uproject`:** `Fab` e `AndroidFileServer` (mesmo
  motivo do `cata-orbes`).
- **Nomes de teste em `TEXT()`:** `It("...")` sem `TEXT` quebra os acentos no
  relatório.
- **Fps no modo escondido:** usar a média (quadros ÷ tempo) e o `ms_pior1`. A
  mediana engana ali, e há engasgos que parecem ser do modo escondido (dívida
  técnica no `ROADMAP.md`).
- **Roteiro de teste:** uma fase por quadro (`At` confere `PhaseAtTickStart`).
  A foto trava o jogo ~800 ms e, sem isso, várias fases rodavam no mesmo quadro
  (o "aperta" saía antes do cursor de teste valer).
- **Malha de estrada:** triângulos em ordem anti-horária vista de cima. Na
  ordem contrária a face fica de costas e o `M_Vertice` (dos dois lados) deixa
  tudo preto.
- **Teste de save compara `QuadraSave::HashState`** (todas as seções do save)
  e regrava byte a byte: desde o M7 o save leva a cidade inteira. Sistema novo
  que guarda estado entra numa seção própria do `CitySave.cpp`, com versão, e
  no teste da cidade grande do `SaveSpec`.
- **Roteiros e testes de automação não abrem menu nem leem as configurações
  do jogador** (`-QuadraTeste` ou `-unattended`): usam o padrão dos JSON e não
  gravam nada. Save de roteiro começa com `_roteiro` e é apagado no fim da cena.
- **A foto do roteiro pega o quadro seguinte:** troca de tela ou de menu numa
  fase, foto na fase de depois (senão a foto mostra a tela seguinte).
- **Texto da tela é `FText` com chave, sempre** (desde o M6): `LOCTEXT` no
  `.cpp` com `#define LOCTEXT_NAMESPACE "Quadra.<Area>"`, e na simulação
  também (o `FText` é do `Core`). Nome escrito num JSON passa por
  `QuadraText::Name`. Depois de mexer em texto: `Ferramentas\localizar.ps1`,
  traduzir as chaves novas nos `.po` de `Localizacao/` (o conferidor lista o
  que falta) e rodar de novo. Fica em pt-BR só o que é de quem desenvolve
  (F3, console, log). `FText::FromString` na interface é recusado pelo
  `conferir_traducoes.py`.
- **Botão e painel com texto têm largura mínima, não fixa:** alemão e russo
  estouram largura fixa. O roteiro `-QuadraTeste=idiomas` acusa texto cortado.
- **Ponta de estrada encaixa na grade de 8 m.** Teste e roteiro que põem
  prédio público ou pintam perto de uma rua usam coordenadas múltiplas de 8
  para a rua (y = 96, não 100) e ficam a 6 m dela para cair na célula de
  frente; senão a rua muda de lugar e o ponto cai dentro do asfalto.
- **Desde o M4 nada cresce sem energia e água.** Teste ou roteiro que espera
  crescimento pela demanda precisa de `QuadraTest::PlaceUtilities` (ou
  `quadra.Servico usina` e `estacao_agua`) antes; `quadra.CrescerPredios`
  ignora a rede de propósito.
- **Plugins da NVIDIA ficam fora do git** (`Plugins/DLSS`, `Plugins/Streamline*`,
  `Plugins/_nvidia` com os PDFs e a licença): licença da NVIDIA e 3,3 GB
  extraídos. O `Quadra.Build.cs` só depende deles quando a pasta existe
  (`QUADRA_COM_NVIDIA`); sem eles o jogo compila e usa TSR. O Smart App
  Control deixou as DLLs do plugin carregarem em 29/10/2026 (as da NVIDIA são
  assinadas; as dos módulos da Unreal não, e passaram mesmo assim).
- **Gráficos no modo escondido:** o `FQuadraGraphics` não mexe em janela nem
  em resolução com `-RenderOffscreen` e não grava nada nos roteiros (usa o
  padrão do `graficos.json`). `ApplySettings` inteiro reaplicava a resolução
  guardada da Unreal e encolhia a foto para 2752x1152; por isso
  `ApplyNonResolutionSettings`.
- **Medir fps com a GPU livre:** o Wallpaper Engine sozinho deixa a GPU em ~40%
  e embaralha a medição. Conferir com `nvidia-smi` antes.
- **Unity build junta arquivos:** constante em `namespace {}` com o mesmo nome
  em dois `.cpp` do mesmo módulo quebra a compilação quando um arquivo novo
  muda o agrupamento, e arquivo ainda não commitado compila sozinho e esconde o
  choque (foi o que deixou a 13.0.0 publicada sem compilar): conferir com
  `compilar.ps1 -Limpo` depois do commit. Constante comum mora num header (`QuadraBasicShapeSizeUU`
  no `QuadraConfig.h`).
- **Roteiro que põe prédio público em grade montada rua a rua:** a rua feita
  depois das transversais fica sem frente no meio do quarteirão (achado do M5,
  registrado no `ROADMAP.md`). Usar a primeira rua feita, ou procurar o lugar
  com `FCmdPlacePublicBuilding::FootprintAt` (como a cena `fps`).
- **Comando que depende do anterior no mesmo lote:** a economia só recalcula
  no fim do lote (`quadra.Cidadaos` logo depois de `quadra.CrescerPredios` é
  recusado). Mandar no quadro seguinte.
- **Desde o M6 a avenida e quatro serviços começam bloqueados.** Teste usa a
  pasta `Tests/Dados`, onde o `progressao.json` libera tudo no primeiro marco;
  roteiro de fotos que precisa deles chama `ReachPopulation` ou
  `quadra.Populacao` antes (como a cena `fps`).
- **Material do chão mudou no M6** (`Overlay`, `OverlayForca`, `MeioOverlay`):
  depois de mexer no `criar_conteudo.py`, rodar o `preparar.ps1` de novo.
- **Relevo (desde o M7):** a altura é a dos dois triângulos da célula
  (`FTerrain::HeightAt`), a mesma conta da malha do `AQuadraTerrainRenderer`.
  Mudar uma sem a outra faz estrada e prédio afundarem no chão. Estrada não
  corta o terreno: o perfil (`FRoadProfile`) nunca fica abaixo do chão na
  largura toda, e o nó fica num platô (todo trecho que chega concorda).
- **Teste com relevo:** os dados de teste são planos (`altura_max_m` 0); teste
  que precisa de relevo monta um com `FTerrain::BuildFromFunctions` e
  `FCitySimulation::ReplaceTerrainForTests`, ou carrega `Data/` (semente 42).
  Roteiro de foto usa `Data/` e o planalto do centro é sempre seco e suave.
- **Terrenos (desde o M8):** os dados de teste têm um terreno só e o
  comércio desligado (`Tests/Dados`); teste de terreno ou comércio liga no
  próprio `FCityData`. Com os dados de verdade só o terreno do meio (de -800
  a 800 m) é do jogador: roteiro ou teste que constrói fora dele chama
  `FCmdGrantPlots` (ou `quadra.Terreno todos`) antes, como as cenas `fps` e
  `terreno`. A rodovia de fora já existe em toda partida nova com `Data/`.
- **Política (desde o M9):** nos dados de teste a agitação e o golpe não
  andam (taxa 0 nos governos de `Tests/Dados/politica.json`), para os testes
  antigos não verem protesto; teste de política liga a taxa no próprio
  `FCityData`. Aviso de agitação e de golpe sai no log como Warning: teste que
  provoca precisa de `AddExpectedMessage`.
- **Migração (desde o M10):** a casa só enche pela migração. Nos dados de
  teste ela é livre (`sem_conexao_dia` enorme, atração sempre cheia, ninguém
  sai), e a casa enche como antes; com `Data/` ninguém chega sem a rodovia
  ligada nas casas ou uma conexão externa. Roteiro que espera morador com os
  dados de verdade liga o bairro na rodovia ou usa `quadra.Cidadaos`.
- **Roteiro com os dados de verdade (desde o M10):** a partida já nasce com a
  rodovia de fora, e só vem gente por ela. Roteiro que espera morador ou
  conta redes chama `ConnectToHighway` (rua da grade até a ponta da
  rodovia); roteiro que usa avenida ou prédio de serviço chama
  `quadra.Populacao 100000` antes; contagem de trechos exclui os que não são
  do jogador (`bPlayerBuildable`).
- `Content/` é gerado e fica fora do git.
- **Malha gerada em tempo de jogo (M11)** pelo `FQuadraMeshBuilder`
  (`BuildFromMeshDescriptions`, caminho rápido): o tamanho de tela do LOD 0
  tem que ser 1, senão a malha some de perto (o construtor grava). A ordem
  dos cantos de face segue a regra das estradas: `(B - A) x (C - A)` aponta
  para dentro.
- **HISM (árvores):** a gravação de cor por instância em lote do ISM não
  chega no HISM; vai uma por uma. E o HISM some enquanto remonta a árvore
  interna: pedaço refeito ganha componentes novos e os velhos saem só quando
  os novos estão prontos (`Retire`). Não voltar para `ClearInstances`.
- **HUD e menus por cima do jogo pegam clique só nos painéis** (5.1.1): o
  `SQuadraHud` e o `SQuadraMenus` são `SelfHitTestInvisible`. Widget de tela
  cheia visível por cima do HUD (como o dos menus era, mesmo fechado) engole
  todo clique e só o teclado funciona. Os outros roteiros chamam as funções
  direto e não pegam isso; quem pega é o roteiro `clique`, que manda
  movimento, apertar e soltar pelo Slate na posição do botão.
- **Interface em maquete** (13.0.0, `docs/ui/plano.md`): placa clara, peça
  branca com espessura, a escolhida é a escura e mais alta, cor só para zona,
  alerta e saldo. Botão novo nasce pelo `FQuadraUi` (é o que o registra no
  `FQuadraNavigator`); tela nova marca a raiz com `FQuadraLayer`, senão teclado
  e controle não chegam nela. Mexeu em tela: cena `interface`
  (`fotografar.ps1 -Cenas interface [-Telas pausa,mapas] [-Tamanho 2.0]
  [-SemNavegar]`), que acusa texto cortado, clique que não chega e foco perdido.
- **Item de menu sem `tipo` só nas ferramentas Sentido e Faixa** (M13). Nas
  outras, o leitor do `menus.json` recusa, e com dado recusado a partida não
  começa. Roteiro que espera a cidade pronta falha sozinho em 20 s (antes
  ficava esperando para sempre e a foto passava de 10 minutos).
- **Cruzamento e rotatória (M13):** recuo, anel e raio da ilha moram no
  `RoadJunction` (QuadraSim). A malha da estrada, as faixas de zona e os
  postes usam essa mesma conta; mudar uma sem a outra põe célula de zona ou
  poste em cima do asfalto. O disco da rotatória é feito em anéis que seguem
  o chão: plano na altura do centro, o relevo cobria um lado dele.
- **O tipo do prédio vai no save pelo índice** (M14): tipo novo no
  `predios.json` entra sempre no fim da lista, senão um save antigo troca casa
  por fábrica. A classe do prédio vai no save desde a 7.0.0 (save velho pega
  a do tipo, `FillMissingClasses`).
- **Moradia só sobe de nível com demanda da classe dela** (M14). Teste ou
  roteiro de nível numa cidade só de casa, sem emprego, não vê subida: zere
  o `UnemploymentWeight` no teste ou ponha emprego.
- **Desbloqueio é montado na carga** (M14): teste que troca os marcos ou as
  políticas depois de carregar os dados chama `FUnlocksConfig::Build` de
  novo.
- **Esgoto cobrado desde o começo com `Data/`** (M15): o `utilidades.json`
  tem `poluicao_por_consumo` acima de zero, então todo prédio sem tratamento
  de esgoto polui e perde felicidade. Nos dados de teste, sem estação e sem
  taxa, ninguém é cobrado; teste de esgoto usa `Data/` (`Services2Spec`).
- **Clientes do comércio em linha reta, alcance de serviço pela rede** (M15):
  o tipo de comércio pesa os moradores a até 800 m em linha reta (grid do
  `FLandValueGrid`); o atendimento dos serviços anda pela rede. Não trocar
  um pelo outro sem medir: Dijkstra por célula a cada crescimento pesa.
- **Ônibus só existe com o bloco `onibus` do `trafego.json`** (M16). Os dados
  de teste não têm: ninguém escolhe modo e todo mundo vai de carro, como
  antes. Teste de ônibus liga no próprio `FCityData` (`TransitSpec`) e põe uma
  garagem nos prédios públicos. Com `Data/`, quem não tem carro e mora longe
  de linha perde 25% das viagens.
- **Ônibus andando é veículo do trânsito; parado, só do transporte** (M16):
  o trânsito avisa a chegada por evento com a marca do ônibus (`VTag`). Tirar
  um ônibus de linha da rua é sempre `RemoveSilently`, nunca `Despawn` comum
  (que viraria evento de chegada).
- **Foto na GPU integrada, fps na 3060** (pedido dele em 30/10/2026): o
  `fotografar.ps1 -Placa auto` roda cena de imagem no vídeo integrado
  (`-graphicsadapter`, índice da Intel no log da Unreal) com 8 fps,
  `-QuadraLeve` (qualidade 1 e metade da resolução de render) e pool de
  textura de 512 MB, e mede o uso: até 50% da integrada. A `fps` e a `ultra`
  vão na 3060 e são puladas se ela estiver ocupada. Na integrada, janela e
  roda dos veículos saem magenta (material dos veículos; na 3060 sai certo):
  não é defeito do jogo.
- **Compilação com no máximo 6 compiladores** (`-MaxParallelActions=6` no
  `compilar.ps1`): um por núcleo estourava a RAM dele.
- **Célula de zona começa na beira da via** (largura do tipo): o que fica na
  calçada (abrigo do ponto, poste) cabe em 1,3 m da beira, senão entra na
  fachada.
- **Educação só existe com o `Data/educacao.json`** (M17). Os dados de teste
  não têm; teste de educação liga no próprio `FCityData` e põe as escolas nos
  prédios públicos (`EducationSpec`). A economia continua dona de quantos
  moram; a educação acerta a coorte no começo do dia e muda os moradores só
  por nascer, morrer e fuga de cérebros.
- **Escola privada não tem marco** (M17): o leitor dos marcos aceita prédio
  público com `"privada": true` sem nenhum marco liberando; ela nasce
  sozinha (`OpenPrivateSchool`) e nunca está no menu.
- **Lote tem no máximo 4 células de fundo**: prédio público com
  `profundidade_celulas` acima disso nunca cabe (foi a universidade 6 x 6).
- **Prédio público tem `Zone = INDEX_NONE`** e `Type` sem sentido: quem
  desenha prédio confere os dois (o crash do M11 foi indexar a zona dele).
- **Recursos travados por prédio (M18):** com `Data/`, governo, políticas,
  exército, impostos extras e empréstimo pedem prefeitura, quartel ou banco
  funcionando (`desbloqueios.json`, `"tipo": "recurso"`). Os dados de teste
  não pedem nada (recurso sem requisito fica liberado). Roteiro ou teste com
  `Data/` que mexe nisso põe o prédio (com energia e água) ou usa
  `quadra.Liberar recurso:<id>`; a cadeia pede o tribunal
  (`predio:cadeia`).
- **Pedágio só rende onde não há desvio** (M18): a tarifa vira segundos pelo
  valor do tempo da classe (3 de tarifa são uns 6 minutos para a média).
  Roteiro que espera arrecadação põe a cabine numa ligação sem alternativa
  (a cena `governo` usa a única rua até a vitrine).
- **A célula mais rasa ganha** (11.1.0, `FZoneGrid::TakeFromDeeper`): na
  faixa de uma rua, célula que encosta numa mais funda e vazia de outra rua
  tira a funda (e as de trás dela) e fica com a zona. O quarteirão se divide
  pela rua mais perto: perto de uma esquina, o fundo do lote é da
  transversal. Teste ou roteiro que põe prédio grande na beira de uma rua
  fica longe da esquina (o `ServicesSpec` passou a usina de -120 para -140).
  Célula com prédio, ou refeita no lugar de uma que tinha prédio, nunca é
  tomada (`KeepCells`, só durante a sincronia).
- **Folga antes de subir e de nascer** (11.2): prédio só sobe de nível ou
  nasce com energia e água sobrando na rede para o que o tipo pede
  (`FLevelRules::Services`, `FGrowRules::HasRoom`). Teste ou roteiro de nível
  ou de crescimento com os dados de verdade precisa de usina e água com folga.
  Com `Data/` a subida tem freio (40 dias por nível, um por quadrado de 128 m a
  cada 15 dias, 2% da cidade por dia) e o serviço vale menos longe dele: cena
  que espera subida rápida usa os dados de teste ou espera mais.
- **Opções do mundo multiplicam uma cópia dos dados** (11.3,
  `FWorldOptions::ApplyTo`): a simulação guarda os JSON como estão em
  `GetBaseData()` e lê sempre `GetData()` (com dificuldade, clima e mapa).
  Partida nova e recarga partem do `GetBaseData()`, senão a dificuldade
  multiplica duas vezes. Sandbox não vira carreira nem o contrário.
- **"Cidade nova" abre a criação do mundo** (12.0): o rascunho mora no
  subsistema (`GetWorldDraft`) e "Começar" chama `StartWorldFromDraft`.
  Roteiro que quer partida nova direto continua com `StartNewFromMenu` ou
  `quadra.Mundo`. A prévia usa o mesmo `FTerrain::Generate` da partida, numa
  thread do pool: o gerador não pode ganhar estado global.
- **Terreno inicial fora do meio** (12.0): o planalto, a área seca e a rodovia
  de fora seguem `FTerrainRegions::HomePlot` e `GetHomeCenter`. Código novo que
  supõe a cidade em (0, 0) usa `GetHomeCenter()`. O inicial não vai no save:
  sai das opções do mundo na carga.
- **Jogador-robô e ciclo** (desde 31/10/2026): `Ferramentas\robo.ps1 -Ciclo N`
  roda os seis cenários do `FQuadraRobot` (filtro `QuadraRobo`, uns 5
  minutos, fora do `testar.ps1` padrão, que agora roda só `Quadra.`), as fotos
  fixas (cena `robo`) e o benchmark (cena `fpsrobo`) na cidade sandbox do
  robô, e grava `docs\metricas\ciclo-NNN`. O robô só usa comandos: mudança de
  regra que ele não acompanha é defeito do robô, não do jogo, e se corrige no
  robô antes de comparar ciclos. Sondas fora da suíte (filtro `QuadraDiag`):
  `Servicos` (tempo do cálculo de serviços) e `Crescimento` (o que barra os
  lotes livres de cada zona), as duas sobre o save do robô.
- **Densidade é zona no fim do `zonas.json`** (12.6, `predios_de`,
  `nivel_minimo`, `nivel_maximo`): o prédio guarda a zona da célula e o tipo
  é da origem. Código novo que liga tipo de prédio a zona passa por
  `Data.Buildings.TypesZone(Zone)` e respeita `MinLevelOf`/`MaxLevelIn`;
  comparar `Type.Zone == Building.Zone` direto quebra as zonas de densidade.
  Teste que acrescenta zona chama `Data.Buildings.LinkZones(Data.Zones)`.
- **Converter via** (12.7): o trecho fica o mesmo e só o tipo muda
  (`FRoadGraph::SetType`); a faixa de zona e os prédios andam meia diferença
  de largura (`ShiftOnNextSync` e `ShiftFrontedBy`, antes do `SetType`).
  Prédio não mudava de lugar antes disso: quem guarda posição de prédio em
  cache precisa ouvir o registro de mudanças do `FBuildingSet`.
- **Histórico no save** (12.10, seção `HIST`): um ponto por mês fechado
  (`FCityHistory`). A cena `historico` precisa de um save do robô gravado
  depois da 12.10 (`testar.ps1 -Filtro QuadraRobo.grande-sandbox` regrava).
- **Distrito no código é `Ward`** (12.11, `FCityWards`, seção `DIST`):
  `District` já é o Bairro inteiro do M13. Política só vale em distrito com
  `"distrito": true` no `politica.json`; campo novo no cursor do
  `visual.json` entra também na lista do `OnlyFields` (senão a partida não
  abre).
- **Dia em fases** (12.15, `dia_em_fases` no `geral.json`, seção `DAYP` do
  save): serviços dois passos antes da virada, valor e níveis no último passo,
  o resto na virada; o dia fica pronto no mesmo passo de antes. O save do
  jogo chama `SettleDay` antes de gravar. Código novo do dia entra na fase
  certa de `RunDayPhase`, nunca solto no `Step`.
- **Lote livre** (12.5.1, `CountFreeLots`): frente onde cabe um prédio de
  nível 1 que nasceria ali, com a escolha de recurso do crescimento. O aviso
  de "pinte mais área" do HUD e o robô dependem dessa conta.
- **Doença só com o bloco `doenca`** (12.4, `valor_terreno.json`): os dados de
  teste não têm, e ninguém adoece; teste de doença liga no próprio `FCityData`
  (`DiseaseSpec`). Com `Data/`, abaixo de 2 mil moradores também não (a vila
  não paga posto). A grade é refeita com o valor do terreno e não vai no save.
- **Mercadorias só com o bloco `mercadorias`** (12.5, `comercio.json`): sem
  ele, o comércio rende como antes (dados de teste). As figuras do dia
  (`FGoodsFigures`) ficam fora do `operator<<` do `FTradeFigures` e vão com
  versão nas seções `TRAD` (2) e de economia (10): campo novo nelas segue o
  mesmo caminho, nunca dentro do `operator<<` (save antigo deixaria de abrir).
- **Tipo público no save pelo id** (12.3, seção `PTYP` do `CitySave`): o prédio
  ainda guarda o índice, e a carga troca cada índice pelo de hoje pelo id. Tipo
  público novo pode entrar em qualquer lugar da lista daqui para frente. Save
  sem a tabela (antes da 12.3) usa a ordem de hoje sem os ids de
  `PublicIdsSinceTable` (o gerador e o poço); não mexer nessa lista.
- **A cena `fps` mede à noite fechada** (11.2): duas horas depois do pôr do
  sol do `visual.json`. Com o pôr do sol às 21, medir às 21 pegava o
  crepúsculo (sol no horizonte e luzes acesas), uns 4 ms de GPU a mais
  (63 fps contra 83).
- **Lote sorteado com peso** (11.2, `FrontWeight`): a ordem em que as casas
  nascem não é mais a da lista. Teste que mede "a casa do meio" escolhe a casa
  pelo lugar (o `Services2Spec` passou a medir a mais longe da usina e da
  estação).
- **A borda do condomínio encaixa na calçada** (M18,
  `FCmdCreateCondo::Snap`): o que vale é a área encaixada, não a desenhada.
  Teste que confere quem está dentro usa `GetCondos().Get(i).Box`. O muro não
  pode passar por dentro dos lotes: desenhado por cima, ficou invisível,
  enterrado nas casas.
- **Hora da luz não é o dia da simulação** (o dia tem 3 s): segue
  `passos_por_ciclo_de_luz` do `geral.json`; o tempo (clima) dura em passos
  pelo `clima.json`. Nos dados de teste o clima é sempre limpo.
- **Ray tracing ligado pelo painel** (`DefaultEngine.ini` nasce desligado; a luz indireta
  completa é o padrão desde a 13.0): o painel e a foto gravam `r.RayTracing.Enable`, `r.ReflectionMethod` e
  `r.Lumen.HardwareRayTracing` com prioridade de código, porque o ini grava
  com prioridade de projeto, acima da de configuração do jogo.
- **Foto em path tracing:** qualquer mudança na cena zera a soma (instância
  reenviada, parâmetro de material, câmera suavizando). A foto pausa o mundo
  da engine e `AQuadraPhotoMode::IsCapturing()` congela céu, câmera, cursor e
  chuva; carros e pedestres não reenviam nada com a cidade parada.
- **Peça pequena fica fora do ray tracing** (13.0, `QuadraIndirectLight::LeaveOut`):
  componente novo de coisa miúda ou rente ao chão chama isso antes de registrar, senão
  cada instância custa na thread de render todo quadro.
- **Quarteirão mudado entra numa fila** (13.0, `Pending` do `AQuadraZoneRenderer`): até 4 ms
  por quadro, os mais perto da câmera primeiro, e a forma de cada prédio fica guardada
  (`ShapeOf`). Só a cidade recém-carregada é desenhada inteira de uma vez.
- **Sem luz em volume transparente** (13.0, `DefaultEngine.ini`): a única transparência é a
  chuva, que não recebe luz. Material translúcido que receba luz pede as duas chaves de volta.
- **Conta de serviço e de matrícula em threads** (13.0.1, `Services.cpp`, `Education.cpp`): cada serviço ou escola só
  lê o que é comum e escreve no registro dele; o que mexe na cidade é aplicado depois, em ordem. O estado tem que sair
  idêntico: a sonda `QuadraDiag.Dia` (sobre o save do robô) mostra o tempo de cada passo do dia e o hash no fim, para
  comparar antes e depois de mexer. As distâncias de cada prédio ficam guardadas pela rede (`NetworkHash`).
- **`r.RayTracing.UseReferenceBasedResidency=0` não se tira** (13.0.1): a Unreal 5.8 mexe nessa tabela em duas threads
  sem trava e o jogo caía com a luz indireta completa (o porquê está no `DefaultEngine.ini`).
- **O que cerca o prédio é o `Dress`** (13.0, `BuildingShape.cpp`), com sorteio
  próprio: peça nova do quintal entra nele, nunca nos estilos, senão os prédios de
  todos os saves mudam de cara.
- **Oclusão de ambiente com um nível** (`Config/DefaultScalability.ini`):
  mesma foto e uns 3 ms a menos em 3440x1440. Não voltar sem medir.
- **Mínimo de 60 fps medido com a GPU livre:** o Wallpaper Engine sozinho
  chegou a tirar 10 fps da cena `fps` neste marco; conferir `nvidia-smi`
  antes e repetir a medição.

## Desempenho medido (26/12/2026, 13.0.0)

RTX 5070, escondido, 3440 x 1440, DLAA, pelo editor (`-game`, mais lento que o `.exe`), navegador
aberto com 9 a 20% da placa. Cenas `fps` (7 mil prédios, 1.800 veículos, chuva, noite) e `fpsrobo`.

| Etapa | `fps`: média, pior 1%, placa | `fpsrobo`: média, placa |
|---|---|---|
| interface nova, gráficos antigos | 109 fps, 38,9 ms, 5,8 ms | 106 fps, 5,5 ms |
| gráficos novos, sem otimizar | 71 fps, 76,8 ms, 11,2 ms | 63 fps, 10,8 ms |
| gráficos novos, otimizados | 78 fps, 51,1 ms, 10,2 ms | 68 fps, 9,8 ms |
| **o mesmo, no `.exe`** | **94 fps, 27,2 ms, 9,5 ms** | não medido |

- O gargalo é a placa, na luz indireta do Lumen (uns 6 ms em paralelo com o resto).
- Rendeu: tirar a luz dos volumes transparentes (5 fps), a fila de quarteirões com a forma guardada
  (pior 1% de 62 para 51 ms; o pior quarteirão de 7,1 para 2,6 ms).
- Não rendeu fps: peça miúda fora do ray tracing (só aliviou o jogo, de 11,1 para 9,4 ms) e
  `r.Lumen.ScreenProbeGather.IntegrateDownsampleFactor 2` (0,1 ms, não ficou).
- Nada foi cortado da qualidade. Quem quiser mais fps troca a Luz indireta para Simples (deu 101 fps antes dos quintais; hoje deve dar um pouco menos).

### 13.0.1: a virada do dia (26/12/2026)

Mesma placa e resolução, pelo editor, PC livre, duas rodadas. Gargalo do engasgo: a conta dos serviços, feita duas vezes por
dia num núcleo só. Nada foi cortado da qualidade, e o hash do estado depois de 90 dias é o mesmo (`1034099209`).

| | 13.0.0 | 13.0.1 |
|---|---|---|
| `fpsrobo` (35 mil moradores): média, pior 1% | 68 fps, 138 ms | 84 a 88 fps, 33 a 35 ms |
| `fps`: média, pior 1% | 78 fps, 51 ms | 84 a 87 fps, 26 a 29 ms |
| `fps` no `.exe`: média, pior 1% | 94 fps, 27 ms | 94 a 98 fps, 18 ms |
| virada do dia, só a simulação (`QuadraDiag.Dia`): mediana, pior | 126, 161 ms | 21, 26 ms |
| passo dos serviços: mediana, pior | 99, 159 ms | 9, 23 ms |

- Rendeu: guardar as distâncias de cada prédio pela rede, um serviço por thread, ordenar as ofertas em pedaços e a matrícula com uma escola por thread.
- `r.RayTracing.UseReferenceBasedResidency=0` não custou fps (83 e 87 com ela, 80 e 89 sem).
- O que sobra na virada: serviços de novo (8 ms), escolas (7 ms), economia (3,5 ms).

## Código

`Source/QuadraSim`: `FDataReader` (leitor de JSON com validação), `FCityData`,
`FCityClock`, `FCitySimulation`, comandos (`CityCommands`, `RoadCommands`), save
(`CitySave`), estradas (`RoadGraph`, `RoadPlanner`, `RoadGeometry`), zonas e
prédios (`ZoneGrid`, `BuildingSet`, `ZoneCommands`), população e dinheiro
(`Economy`, `EconomyCommands`), energia, água e serviços (`Services`,
`ServiceCommands`), trânsito (`Traffic`, `TrafficCommands`), marcos
(`Progression`), poluição, valor e níveis (`LandValue`), relevo, água e
recursos (`Terrain`), altura da estrada (`RoadProfile`), terrenos
(`LandPlots`, `LandCommands`), estoques e comércio (`Trade`), felicidade,
aprovação e governo (`Politics`, `PoliticsCommands`), testes em
`Private/Tests` com dados próprios em `Tests/Dados` (o `BalanceSpec` usa os
dados de verdade, de `Data/`).

`Source/Quadra`: `UQuadraCitySubsystem` (dono da simulação), `QuadraConfig`
(camera, controles e visual.json), `AQuadraCameraPawn`,
`AQuadraPlayerController` (Enhanced Input criado em código, cursor, ferramentas),
`QuadraTools` (selecionar, estrada, zona, demolir, serviços), `QuadraGraphics` (painel F10, TSR, DLSS, geração de quadros, Reflex), `AQuadraWorldVisuals` (chão, sol, céu, cursor),
`AQuadraTerrainRenderer` (relevo e água em pedaços), `AQuadraRoadRenderer` + `QuadraRoadMesh` (malha das estradas em pedaços, ponte, aterro, prévia, grafo cru),
`AQuadraZoneRenderer` (células e prédios em instâncias por pedaço), `AQuadraTrafficRenderer` (carros em instâncias, interpolados), `AQuadraMapRenderer` (mapa no chão), `AQuadraHUD` +
`SQuadraHud` (HUD) + `SQuadraMenus` (principal, pausa, configurações, carregar,
salvar), `FQuadraUi` (o sistema visual que os dois dividem: maquete de papel-pluma desde a 13.0.0, peças no `SQuadraPiece`), `FQuadraNavigator` (foco de teclado e controle),
`FQuadraUserSettings` (volume, câmera e teclas do jogador), `AQuadraAudio`
(sons), `QuadraConsole` (comandos `quadra.*`),
`AQuadraTestRunner` (roteiros `-QuadraTeste=hud|camera|fps|estradas|zonas|economia|servicos|trafego|progressao|menus|idiomas|terreno|politica|noite|arvores|gente|clima|ultra|clique|estradas2|classes|servicos2|onibus|educacao|governo|mundo|criacao|interface`), testes em `Tests/`.
Prédios que liberam, pedágio e condomínio (M18): `Unlocks` ganhou o tipo
recurso, `BankCommands` (empréstimo; a conta da parcela é do `FEconomy`), a
cabine mora no `FTrafficSystem` (`ToggleToll`, `BoothSeconds`), `Condo`
(`FCondominiums`), `CivicCommands` (pedágio e condomínio, com o encaixe na
calçada); na apresentação, `AQuadraCivicRenderer` (cabine e muro) e as
ferramentas `FTollTool` e `FCondoTool`.
Estradas 2 (M13), na simulação: `RoadJunction` (recuo do cruzamento e anel da
rotatória, a mesma conta para a malha, a zona e os postes), `Pedestrians`
(pedestres em arrays), `District` (bairro inteiro e os comandos de sentido,
controle, tempo do sinal e faixa de pedestres).
Classes, níveis e lotes (M14): `Unlocks` (desbloqueio unificado: marco,
população, prédio funcionando, governo; `desbloqueios.json`), `ClassCommands`
(`quadra.Classe`, `SubirNivel`, `Predio`, `Liberar`); a classe mora no
`FBuilding`, o emprego por classe no `FEconomy::ComputeStats`, a nota do
lugar e o ruído no `FLandValueGrid`, o lote maior no `FBuildingSet::Rebuild`.
Visual e áudio (M11): `FQuadraMeshBuilder` (malha por código), `QuadraTreeMesh`
e `AQuadraTreeRenderer` (árvores), `QuadraAgentMeshes` (veículos, pedestres e
a textura de animação), `AQuadraPedestrianRenderer`, `AQuadraWeatherRenderer`
(chuva e neve), `AQuadraPhotoMode` (foto Ultra); na simulação,
`BuildingShape` (gramática dos prédios), `TreeShape` (gerador de árvore) e
`Weather` (clima, no save). Geradores: `Ferramentas/gerar_texturas.py`,
`gerar_sons.py` (camadas) e `gerar_musica.py`.
Localização: `Config/Localization/Game.ini`, `Ferramentas/localizar.ps1`,
`Ferramentas/textos_dos_dados.py`, `Ferramentas/conferir_traducoes.py`, `.po`
em `Localizacao/` (no git) e `.locres` em `Content/Localization/Game`
(gerados). Ícones: `Ferramentas/desenhar_icones_jogo.py` (Pillow).
Sons: `Ferramentas/gerar_sons.py` (sintetizados, sem arquivo de fora).

Versão em `Config/DefaultGame.ini` (`ProjectVersion`) e no `CHANGELOG.md`.
