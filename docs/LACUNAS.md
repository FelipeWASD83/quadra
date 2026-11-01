# Lacunas: o Quadra contra um city builder completo

Auditoria de 31/10/2026, na versão 12.0.0: código (`Source/`), dados
(`Data/`), `ROADMAP.md`, `DESIGN.md`, `CHANGELOG.md` e as fotos da última
regressão (28 cenas em 3440 x 1440 e as de interface em 1080 x 1920).
Referência: mecânicas de city builder do porte dos maiores do gênero, base e
expansões. Mecânica pode ser inspirada; nome, marca, texto e asset não.

**Como ler:** estado é *existe*, *parcial* ou *não existe*. Prioridade segue a
ordem pedida: profundidade da simulação que afeta toda partida > infraestrutura
e serviços > informação e qualidade de vida > conteúdo de expansão >
ferramentas de criação. Tamanho: **P** cabe num ciclo, **M** dois ou três,
**G** quatro ou mais (quebrado em ciclos quando entrar). O id (`L01`...) é o
que o `CICLOS.md` cita. Item feito ganha a versão na coluna de estado.

## O que já existe (resumo da auditoria)

- **Estradas:** rua, mão única, avenida, avenida larga, rodovia urbana, rampa,
  via de serviço, calçadão, curva; ponte e aterro pelo perfil; sentido, faixa
  de pedestres, sinal com tempo editável, pare, preferência, três rotatórias,
  pedágio; bairro inteiro (grade, quarteirões longos, radial, orgânico, sem
  saída) com desfazer próprio.
- **Zonas:** residencial, comercial, industrial, escritório; nível de 1 a 5
  que sobe com valor, serviço e demanda da classe, com freio; três classes
  (baixa, média, alta); condomínio.
- **Simulação:** demanda por zona e classe, emprego casado globalmente,
  migração pela rodovia e conexões, coortes por idade com nascimento, morte e
  educação, felicidade, aprovação, protesto, greve, golpe, dois governos,
  nove políticas globais, exército, impostos por zona e por classe, impostos
  extras, empréstimos, falência.
- **Utilidades e serviços:** energia (gás, carvão, solar, eólica) e água e
  esgoto pela rede de ruas; polícia, bombeiro, saúde (posto, hospital,
  heliporto), lixo (coleta, aterro, reciclagem), parque, praça, correio,
  biblioteca, cemitério, cadeia, escolas públicas e privadas, prefeitura,
  banco, quartel, tribunal. Alcance pela rede com queda suave (11.2).
- **Trânsito:** carros e caminhões de verdade em rota com congestionamento,
  pedestres, veículos de serviço, ônibus com linhas, pontos, garagem e tarifa;
  conexões externas (trem, porto, aeroporto, heliporto) como capacidade.
- **Terreno e mundo:** relevo, rios e lagos, recursos (fertilidade, madeira,
  minério, petróleo, água subterrânea) com estoque, terrenos compráveis,
  comércio exterior (exportação, importação), clima (limpo, nublado, chuva,
  tempestade, neblina, neve), dia e noite, criação do mundo com prévia,
  dificuldade e sandbox.
- **Informação:** 20 mapas no chão (valor, poluição, ruído, polícia,
  bombeiro, saúde, lixo, energia, água, felicidade, aprovação, classe, nível,
  terrenos, recursos, educação...), orçamento com abas, avisos, marcos com
  aviso, F3 de depuração, foto Ultra em path tracing.
- **Não tem nada parecido com:** painel ao clicar num prédio, gráfico ao
  longo do tempo, desfazer geral, salvamento automático, verba por serviço,
  distrito com nome e política, incêndio ou crime como evento, carga por
  caminhão, turismo, metrô e afins, desastres, estações do ano, editor de
  mapa.

## Tabela

### 1. Profundidade da simulação (afeta toda partida)

| Id | Recurso | Estado | Prioridade | Depende de | Tamanho |
|---|---|---|---|---|---|
| L01 | Densidade escolhida pelo jogador (baixa, média, alta para residencial e comercial; nível sobe dentro da faixa) | existe (12.6.0, ciclo 11: baixo até o nível 2, alto nasce no 3; a zona de antes faz o papel da média; o robô ainda não usa) | alta | zonas, `predios.json` (tipos por densidade, índice no fim) | M |
| L02 | Verba por serviço ajustável (barra de 50% a 150%: cobertura, capacidade e custo) | existe (12.1.0, ciclo 5) | alta | `Services`, orçamento | P |
| L03 | Crime como taxa que sobe sem polícia, afeta felicidade, valor e migração; cadeia esvazia a delegacia | existe (12.2.0, ciclo 6: por célula, cortado pela polícia, tira felicidade e valor; a migração sente pela felicidade) | alta | `LandValue`, `Politics` | M |
| L04 | Incêndio como evento: prédio pega fogo, bombeiro apaga ou ele queima e vira ruína; risco maior sem cobertura | existe (12.3.0, ciclo 7; sem chama nem fumaça ainda) | alta | veículos de serviço (existem), `BuildingSet` | M |
| L05 | Saúde e doença: poluição e água suja adoecem, hospital trata, morte sobe sem saúde | existe (12.4.0, ciclo 8: por célula, da poluição, do ruído e do esgoto sem tratamento, cortada pela saúde; tira felicidade e soma mortes; só a partir de 2 mil habitantes) | alta | `Education` (coortes), `LandValue` | M |
| L06 | Lixo que acumula no prédio sem coleta (o prédio sem coleta suja, perde valor e abandona) | existe (12.13.0, ciclo 18: dias sem coleta por prédio, perde valor e felicidade a partir de 2 mil habitantes; não abandona, de propósito) | média | `Services` | P |
| L07 | Cadeia de mercadorias local: comércio precisa de produto da indústria local ou importado; falta de produto tira o comércio | existe (12.5.0, ciclo 9: agregado por dia, local primeiro, importado rende menos, sobra exportada; a falta tira renda do comércio, não a demanda dele) | alta | `Trade` | M |
| L08 | Carga por caminhão: as mercadorias andam pela rua (indústria → comércio, indústria → saída) e entopem o trânsito | não existe (caminhão só como carro) | média | L07, `Traffic` | M |
| L09 | Ruído e poluição do solo afetando saúde | existe (12.4.0, ciclo 8, pela doença; poluição do solo como camada própria não existe) | média | L05 | P |
| L10 | Poluição da água: esgoto sem tratamento suja o rio a jusante, captação ali puxa água suja | parcial (esgoto polui o ar da conta, não a água) | média | `Terrain` (rios), `Services` | M |
| L11 | Turismo: turistas chegam pelas conexões, gastam no comércio, hotéis, atrações e receita própria | não existe | média | conexões externas, L33 | M |
| L12 | Uso misto (térreo comercial, moradia em cima) | não existe | baixa | L01 | M |
| L13 | Zonas especializadas (lazer, turismo, produção local, polo de tecnologia, moradia ecológica) | não existe | baixa | L01, L11 | M |
| L14 | Envelhecimento em ondas visível (gráfico por idade) e cuidado de idoso e creche | parcial (coortes existem; sem creche e asilo) | baixa | L23 | P |

### 2. Infraestrutura e serviços

| Id | Recurso | Estado | Prioridade | Depende de | Tamanho |
|---|---|---|---|---|---|
| L15 | Converter via no lugar (trocar tipo sem demolir, mantendo os prédios) | existe (12.7.0, ciclo 12: modo Converter na estrada; só a esquina perde prédio) | alta | `RoadCommands` | P |
| L16 | Linhas de transmissão de energia como rede própria (usina longe da cidade) | não existe (energia anda pela rua, decisão do M4) | baixa | decisão do M4: estender, não trocar | M |
| L17 | Eólica dependente de mapa de vento; solar dependente de clima | parcial (as duas têm capacidade fixa) | média | `Terrain`, `Weather` | P |
| L18 | Hidrelétrica (barragem no rio), nuclear, geotérmica, petróleo | parcial (gás, carvão, solar, eólica) | baixa | `Terrain` | M |
| L19 | Aquecimento no inverno (consumo extra de energia com frio) | não existe | baixa | L41 | P |
| L20 | Incinerador e estação de transbordo de lixo | parcial (aterro e reciclagem) | baixa | `Services` | P |
| L21 | Crematório e coleta de corpos (morte vira demanda de serviço) | parcial (cemitério guarda quem morre, sem coleta) | baixa | `Education` | P |
| L22 | Ambulância, viatura e helicópteros com efeito real (atendem chamado) | parcial (andam como carga no trânsito) | média | L03, L04, L05 | M |
| L23 | Creche e asilo | não existe | baixa | coortes | P |
| L24 | Internet e telecomunicação | não existe | baixa | `Services` | P |
| L25 | Limpa-neve no inverno (neve acumula na rua e deixa o trânsito lento) | parcial (neve só visual e clima) | baixa | `Weather`, `Traffic` | P |
| L26 | Desastres naturais (terremoto, tornado, enchente, incêndio florestal, meteoro) com abrigo, alerta, evacuação e reconstrução, opcional na criação do mundo | não existe | baixa | L04, criação do mundo | G |
| L27 | Transporte público além do ônibus: bonde, metrô, trem urbano, monotrilho, teleférico, balsa, táxi, aeroclube | não existe | média | `Transit` (linhas e pontos já existem) | G (metrô primeiro: M) |
| L28 | Terminais de integração e estatística por linha (passageiros por dia, lotação) | parcial (o painel diz a linha, sem histórico) | média | L35 | P |
| L29 | Estacionamento (na rua e prédio), ciclovia e bicicleta como modo | não existe (bicicleta só como "chegou de outro jeito") | baixa | `Traffic` | M |
| L30 | Vias elevadas, túnel, viaduto e trevo | não existe (ponte só sobre água e vale; adiado do M13 e M7) | média | `RoadProfile` | G |
| L31 | Conexão de faixas e prioridade por cruzamento na mão | parcial (controle por cruzamento existe; faixas, não) | baixa | `Traffic` | M |
| L32 | Nome de rua, cais, muro de contenção, barreira de ruído, rota de caminhão restrita | não existe | baixa | L08 para a rota | P cada |
| L33 | Distritos desenhados e nomeados, com política e imposto por distrito | existe (12.11.0, ciclo 16: áreas retangulares numeradas, imposto de -5 a +5 e três políticas locais; sem nome escolhido pelo jogador) | alta | `Politics`, `Economy` | M |
| L34 | Áreas especiais com nível próprio: indústria especializada com cadeia bruto → processado → produto e armazéns; parque com portaria e ingresso; campus; polo financeiro | não existe (campus parcial: faculdade e universidade sem área) | baixa | L33, L07 | G |

### 3. Informação e qualidade de vida

| Id | Recurso | Estado | Prioridade | Depende de | Tamanho |
|---|---|---|---|---|---|
| L35 | Painel ao clicar em prédio (moradores, vagas, classe, nível, serviços, felicidade, o que falta para subir), trecho, veículo | parcial (12.9.0 e 12.12.0, ciclos 14 e 17: prédio de zona, com o que falta para subir, e trecho; veículo não, a cidade é agregada) | alta | — | M |
| L36 | Gráficos ao longo do tempo (população, caixa, receita e despesa, demanda, desemprego, felicidade) | existe (12.10.0, ciclo 15: aba Histórico do orçamento) | alta | histórico no save | M |
| L37 | Feed de notificações e rede social da cidade com reclamação e evento (nome próprio) | parcial (avisos e toasts soltos) | média | L36 (histórico) | M |
| L38 | Salvamento automático configurável | existe (12.8.0, ciclo 13: aba Jogo, 3 saves que se revezam) | alta | `UQuadraCitySubsystem` | P |
| L39 | Desfazer geral (última construção, com reembolso) | parcial (só o bairro inteiro) | média | comandos | M |
| L40 | Overlays que faltam: crime, transporte (linhas), vento, água subterrânea, densidade, saúde como doença | parcial (33 mapas, com água subterrânea; crime no ciclo 6 e doença no ciclo 8) | média | L03, L05, L17 | P cada |
| L41 | Ferramentas de zonear: pincel, preencher (quarteirão), retângulo, apagar | parcial (retângulo e apagar) | média | `ZoneCommands` | P |
| L42 | Painel de marcos com recompensas, conquistas, tutorial ou conselheiro | parcial (marcos com aviso; sem conquistas nem conselheiro) | média | `Progression` | M |
| L43 | Seguir cidadão ou veículo com a câmera; cidadão inspecionável | não existe (cidade agregada, sem cidadão individual) | baixa | L35 | M |

### 4. Conteúdo de expansão

| Id | Recurso | Estado | Prioridade | Depende de | Tamanho |
|---|---|---|---|---|---|
| L44 | Prédios únicos e monumentos liberados por conquista | não existe | baixa | L42 | M |
| L45 | Decoração: pincel de árvores, props, praças | parcial (árvores do mapa, praça e parque como serviço) | baixa | — | M |
| L46 | Eventos (show, jogo no estádio, maratona) | não existe | baixa | L11 | M |
| L47 | Estações do ano (verão e inverno mexendo em clima, consumo e visual) | não existe (neve sorteada em qualquer data) | média | `Weather` | M |
| L48 | Temas de mapa (temperado, tropical, boreal, inverno) | não existe | baixa | L47, criação do mundo | M |
| L49 | Cenários com objetivo e condição de vitória ou derrota | não existe (só falência e golpe como derrota) | baixa | L36 | M |

### 5. Ferramentas de criação

| Id | Recurso | Estado | Prioridade | Depende de | Tamanho |
|---|---|---|---|---|---|
| L50 | Editor de mapa (relevo, água, recursos, conexões) | não existe | baixa | criação do mundo | G |
| L51 | Terraplanagem completa | não existe (adiada do M7; o save já tem lugar) | baixa | `Terrain`, renderer | M |
| L52 | Mover e girar prédio | não existe | baixa | `BuildingSet` | M |
| L53 | Guias e encaixe (paralela, ângulo) | parcial (encaixe em grade de 8 m, nó e trecho) | baixa | `RoadPlanner` | P |
| L54 | Câmera livre ou cinemática | parcial (foto Ultra existe; câmera presa ao alto) | baixa | `QuadraCameraPawn` | P |

## Itens que eu acrescento (não estavam na lista)

| Id | Recurso | Estado | Prioridade | Por quê | Tamanho |
|---|---|---|---|---|---|
| L55 | Jogador-robô, métricas e benchmark (ferramenta do ciclo) | existe (ciclo 0) | alta | pedido na Parte 3; sem ele o ciclo não enxerga | M |
| L56 | Cidade do benchmark com 472 prédios abandonados e 1979 que desceram de nível | resolvida (ciclo 15: é a cena `fps`, montada só com usinas e estações, sem serviço nem esgoto; o benchmark do ciclo é o `fpsrobo`, na cidade do robô, com 2 a 8 abandonados) | alta | a cena `fps` monta a cidade sem serviço; ver se é só a cena ou se é balanço | P |
| L57 | Quem não mora em lugar nenhum (sem-teto) e quem sai da cidade por motivo, visível | parcial (migração conta, motivo não aparece) | média | ajuda a ler a trava de população | P |
| L58 | Imposto com efeito por classe visível no orçamento (quanto cada classe rende) | parcial | baixa | balanço | P |
| L59 | Lixo: aterro enche em meses e lixo para fora custa mais que o imposto (achado do robô) | existe (12.0.1, ciclo 1) | alta | — | P |
| L60 | Golpe com cidade feliz: sem quartel não dá para pagar o exército; o aviso não diz o que fazer | existe (12.0.3, ciclo 3) | alta | — | P |
| L61 | Começo do Difícil: usina e estação grandes demais para a vila; falta opção pequena e barata | existe (12.0.4 e 12.3.0: gerador a diesel e poço artesiano) | média | — | P |
| L62 | Engasgo na cidade grande: o dia inteiro da simulação num quadro só (255 ms com 33 mil; 155 ms são o `Services.Update`, duas vezes por dia) | parcial (12.0.2: 203 → 159 ms; 12.15.0, ciclo 20: o dia em fases, o passo da virada de uns 137 para uns 73 ms pelo perfil; falta medir o pior 1% com a placa livre e tirar da virada o recálculo da rede depois do crescimento) | alta | perfil do dia | M |
| L63 | Cor da zona aparece debaixo dos prédios mesmo sem a ferramenta de zona (o chão da cidade fica amarelo, roxo e azul) | polimento | baixa | — | P |

## Próximos da fila

Depois das ferramentas do ciclo (L55), pela regra do ciclo (bug > trava >
fps > lacuna alta > polimento), as lacunas altas na ordem das categorias:
simulação (L02 verba por serviço, L03 crime, L04 incêndio, L05 saúde, L07
cadeia de mercadorias, L01 densidade), infraestrutura (L33 distritos, L15
converter via), informação (L35 painel do prédio, L36 gráficos, L38
salvamento automático). A ordem muda quando a avaliação de um ciclo achar
coisa quebrada.
