# Changelog

## 13.0.1 (26/12/2026)

**Mudou**
- A virada do dia não trava mais a cidade grande: a conta dos serviços e das escolas agora usa vários núcleos do processador e dá o mesmo resultado. Construir numa cidade grande também responde mais rápido, porque refaz a mesma conta.

**Corrigido**
- O jogo podia fechar sozinho, de vez em quando, com a luz indireta completa ligada.

## 13.0.0 (26/12/2026)

**Novo**
- Interface refeita do zero: tudo na tela agora são peças brancas de maquete, com espessura, que sobem com o mouse e afundam no clique. Cor só aparece quando diz alguma coisa (zona, alerta, saldo), e a letra ficou maior.
- Menu principal novo: uma maquete branca da cidade ocupa a tela inteira, e cada opção é um quarteirão que acende colorido quando o mouse passa. Continuar mostra a última cidade, a data e o caixa.
- A demanda das zonas virou quatro prédios que crescem no painel do alto.
- Alertas (falta de água, incêndio, falta de área e outros) aparecem no meio do alto da tela, e clicar neles abre a categoria que resolve.
- Orçamento em tela cheia, com barras por receita e despesa e os gráficos ao lado.
- Controle: o direcional anda pelos botões, A confirma, B volta, os analógicos mexem a câmera. No teclado, Tab e setas fazem o mesmo.
- Opções novas em Configurações, Jogo: tamanho da interface, informação na tela (completa, mínima, nenhuma) e mapas em azul e laranja. Em Câmera, inverter a inclinação.
- Luz indireta com ray tracing: a parede na sombra recebe a luz do chão e do céu, e à noite as janelas acesas clareiam o que está em volta. É o padrão em placa com ray tracing. Em Configurações, Vídeo, a opção Luz indireta volta para a simples ou desliga, e deixa o jogo mais leve.
- Os postes mais perto da câmera iluminam de verdade a rua, as fachadas e as árvores. Os de longe continuam com a mancha pintada no asfalto.
- Os lotes ganharam vida: casa com entrada de garagem, carro parado, cerca viva ou de madeira, arbustos e, em algumas, placa solar no telhado; carros nas vagas pintadas; contêineres e caixotes no pátio das fábricas.
- Árvores nas calçadas e nos quintais, calçada de verdade na beira das ruas, e chão de lote com grama, jardim, piso ou pátio conforme a zona.

**Mudou**
- A cor das zonas no chão só aparece com uma ferramenta de construção na mão. Fora disso a cidade parece cidade.
- Fachadas com persiana em alturas diferentes e vidro recuado, e parede sem janela com tijolo, chapa ou painel de concreto. O gramado tem moita e falha.
- A virada do dia engasga menos o desenho: os quarteirões que mudaram são refeitos aos poucos, começando pelos mais perto da câmera.
- De perto a imagem não estoura mais para o branco de dia, e com chuva o dia fica mais escuro.
- Paredes com janelas e andares, terreno com relevo de cor e luz nova: de dia menos lavada, de noite mais clara e com brilho nos postes.
- A coordenada do cursor e os botões Info e Gráficos saíram da tela. O F3 e o F10 continuam na tecla.

## 12.15.1 (26/12/2026)

**Mudou**
- O jogo ganhou `.exe` próprio: abre sem o editor da Unreal. As cidades salvas e os ajustes foram levados para ele.

**Corrigido**
- Os dois últimos botões da barra de construção não têm tecla, e o selo deles lia memória fora da lista: no jogo empacotado isso fechava o jogo assim que a tela aparecia.

## 12.15.0 (01/11/2026)

**Mudou**
- A virada do dia pesa menos na cidade grande: os serviços e o valor do terreno são calculados nos dois últimos passos do dia, e só o resto fica na virada. Pela medição do dia da cidade grande do robô, o passo mais pesado cai de uns 137 ms para uns 73 ms. Dá para voltar ao jeito antigo com `"dia_em_fases": false` no `geral.json`.
- Salvar (na mão ou no automático) anda no máximo dois passos antes de gravar, para o save nunca cair no meio das fases do dia.

## 12.14.0 (01/11/2026)

**Mudou**
- Política ligada num distrito agora mexe também na aprovação, na proporção da população que mora nele (a fiscalização num distrito grande deixou de dar receita sem custo de aprovação).
- Política que já está ligada na cidade inteira não soma de novo no distrito nem é cobrada duas vezes, e não dá para ligá-la no distrito.
- Trocar de governo desliga, também nos distritos, as políticas que o governo novo não permite.
- Residencial e comercial baixo e alto usam o imposto da zona de origem: a aba Impostos voltou a ter uma linha por zona, e mudar o imposto da residencial vale para as três. Save antigo com impostos diferentes abre com o da origem.

## 12.13.1 (01/11/2026)

**Corrigido**
- A partir do 9º, o distrito sumia da lista do Governo e não dava para mudar nada nele pela tela. Agora a cidade tem no máximo 8 distritos, todos na lista.
- A ferramenta Distrito só criava distrito novo. Começando o desenho dentro de um distrito, a área agora entra nele.
- O painel do prédio dizia "sem coleta há 30 dias" para sempre num prédio sem coleta há muito mais tempo; agora diz "há mais de 30 dias".

## 12.13.0 (01/11/2026)

**Novo**
- Lixo acumulado: a partir de 2 mil habitantes, prédio sem coleta de lixo junta lixo dia a dia. Em 15 dias fica sujo: perde valor do terreno (e pode descer de nível) e quem mora fica menos feliz. Com a coleta passando, volta ao normal. O painel do prédio diz há quantos dias ele está sem coleta.

## 12.12.0 (01/11/2026)

**Novo**
- Painel do trecho: com Selecionar, clique numa via para ver o tipo, o comprimento, as faixas por sentido, a velocidade, se é mão única, quanto ela está ocupada agora em cada sentido, a manutenção do mês e o pedágio, se houver.

## 12.11.0 (01/11/2026)

**Novo**
- Distritos: ferramenta "Distrito" no menu Governo. Arraste uma área e, no painel do Governo, mude o imposto só ali (de -5 a +5 pontos sobre o da zona) ou ligue, só ali, o incentivo verde, a saúde gratuita ou a fiscalização de impostos. A política no distrito custa pela parte da população que mora nele. Fica salvo com a cidade.
- Comandos de console `quadra.Distrito`, `quadra.DistritoImposto` e `quadra.DistritoPolitica`.

## 12.10.0 (01/11/2026)

**Novo**
- Histórico: aba nova no orçamento com gráficos mês a mês de população, caixa, receita e despesa, felicidade e aprovação, desemprego e demanda de moradia, comércio e indústria. Um ponto por mês fechado, guardado no save (até 50 anos). Save antigo abre com o histórico vazio e começa a contar dali.

## 12.9.0 (01/11/2026)

**Novo**
- Painel do prédio: com Selecionar, clique num prédio para ver nome, nível, zona e classe, moradores ou vagas, valor do terreno, energia, água e esgoto, e o que falta para ele subir de nível (valor do terreno, serviços, rede, procura da classe, correio ou o marco da cidade). Com tudo pronto, diz em quantos dias sobe. Fecha com Esc, com "Fechar" ou clicando fora.

## 12.8.0 (01/11/2026)

**Novo**
- Salvamento automático: enquanto o tempo anda, a cidade é salva sozinha a cada 10 minutos em três saves que se revezam (automatico-1 a automatico-3), sempre por cima do mais velho. Pausado ou com um menu aberto, não salva. Embaixo da data aparece "Salvo automaticamente" por alguns segundos.
- Aba "Jogo" nas configurações, para mudar o intervalo (de 5 em 5 minutos até 60) ou desligar.

**Mudou**
- As abas das configurações quebram linha quando o nome não cabe (alemão e russo).

## 12.7.0 (01/11/2026)

**Novo**
- Converter via: modo "Converter" na ferramenta de estrada (ao lado de Curva). Escolha o tipo de via e clique num trecho para trocar o tipo no lugar, sem demolir: rua vira avenida, avenida vira rua, mão dupla vira mão única. Custa a via nova menos o reembolso da velha. Os prédios e a zona dos lados recuam ou avançam junto com a largura; só sai prédio de esquina que deixa de caber.
- Comando de console `quadra.ConverterVia x y tipo`.

## 12.6.0 (01/11/2026)

**Novo**
- Densidade: quatro zonas novas no zoneamento. Residencial baixo e comercial baixo ficam em casas, sobrados e lojas térreas (nunca passam do nível 2). Residencial alto e comercial alto já nascem em prédio de nível 3 e sobem até o 5; são liberados quando a cidade chega a 2 mil habitantes. A residencial e a comercial de antes continuam iguais, crescendo até onde a cidade deixa.
- Cada zona nova tem cor, ícone e imposto próprios.

## 12.5.1 (01/11/2026)

**Corrigido**
- O aviso "tem demanda e nenhum lote livre: pinte mais área" não aparecia para a indústria quando sobravam só faixas estreitas entre galpões: a contagem de lotes livres olhava só o fundo do prédio mais raso (o poço de petróleo, de uma célula de largura). Agora um lote só conta como livre se cabe nele um prédio que nasceria ali.

## 12.5.0 (01/11/2026)

**Novo**
- Mercadorias: a indústria comum produz mercadoria e o comércio vende. O comércio vende primeiro o que a indústria da cidade faz; o que falta vem de fora pela rodovia e rende um pouco menos, e o que sobra é exportado e paga a parte da cidade. Comércio sem mercadoria nenhuma (sem indústria e sem rodovia) rende 60%.
- O orçamento mostra as mercadorias do mês: quanto a indústria faz, quanto o comércio pede, quanto chega e quanto vem de fora.

**Mudou**
- A doença sobe aos poucos entre 2 mil e 4 mil habitantes, em vez de ligar inteira nos 2 mil (a felicidade caía num dia só).
- A linha "Perdido por falta de insumo" do orçamento conta também o comércio sem mercadoria.

## 12.4.0 (01/11/2026)

**Novo**
- Doença: a partir de 2 mil habitantes, poluição e barulho deixam parte dos moradores doente (o esgoto sem tratamento conta como poluição). Doente fica menos feliz e morre mais cedo. Posto de saúde e hospital cortam até 80% da doença onde atendem.
- Mapa de doença (tecla M ou janela de mapas), com a legenda explicando de onde ela vem e quem trata.

**Corrigido**
- A legenda dos mapas de crime e de doença repetia o nome do mapa logo embaixo do título.

## 12.3.0 (01/11/2026)

**Novo**
- Incêndio: a partir de 2 mil habitantes, prédios podem pegar fogo. Com bombeiro cobrindo, o fogo apaga no dia seguinte; sem bombeiro, o prédio queima até o chão em três dias e o fogo pode passar para o vizinho. O prédio queimando fica escuro e o painel avisa quantos queimam e quantos estão sem bombeiro.
- Gerador a diesel e poço artesiano: energia e água pequenas e baratas para a vila do começo (160 de capacidade cada, desde o primeiro marco).
- Comando de console `quadra.Fogo x y` (põe fogo num prédio, para testar).

**Mudou**
- O quartel de bombeiros é liberado no povoado (300 habitantes), não mais no bairro.

**Corrigido**
- A subida de nível de um prédio olhava a folga de energia e água sem descontar dela, e o crescimento do mesmo dia passava da capacidade da rede.
- Save: o tipo dos prédios públicos agora vai no save pelo nome; com os prédios novos no meio da lista, um save antigo trocaria um prédio por outro. Save antigo continua abrindo certo.

## 12.2.0 (01/11/2026)

**Novo**
- Crime: cada pedaço da cidade tem crime, que sai de quem mora ali (a classe baixa pesa mais que a alta) e de quem trabalha ali. A polícia corta até 85% dele onde atende. O crime tira felicidade de quem mora e valor do terreno.
- Mapa de crime (tecla M ou janela de mapas), com a legenda explicando de onde ele vem e o que corta.

## 12.1.0 (01/11/2026)

**Novo**
- Verba por serviço: a aba nova "Verbas" do orçamento tem uma linha para cada serviço (energia, água, esgoto, polícia, bombeiros, saúde, lixo, lazer, correio, biblioteca, educação e cemitério), de 50% a 150% do normal, em passos de 10%. A capacidade e a manutenção andam junto com a verba, e o alcance vai de 75% (com 50%) a 125% (com 150%). A escola privada não depende dela. Fica salva com a cidade; save antigo abre com tudo em 100%.
- Comando de console `quadra.Verba` (lista ou muda a verba de um serviço).

**Corrigido**
- As abas compridas do orçamento (Políticas e Verbas) entravam por trás da barra de construção no monitor largo; agora a rolagem para em cima dela.

## 12.0.4 (01/11/2026)

**Mudou**
- A imigração começa com 25% de felicidade (era 35%): a vila sem serviço nenhum cresce devagar, em vez de parar. Com 60% ou mais nada muda.

**Novo**
- Quando ninguém quer vir morar, o painel diz por quê, com os números: felicidade baixa demais (e o que ajuda) ou desemprego alto demais (e que faltam vagas).

**Corrigido**
- No Difícil, a vila do começo, sem serviços, ficava com 33% de felicidade, ninguém chegava e a cidade não saía dos 400 habitantes.

## 12.0.3 (01/11/2026)

**Novo**
- Aviso antes do golpe: quando a cidade passa de 70% da população em que o exército começa a cobrar soldo (8 mil na república), o painel avisa e diz o que fazer: construir um quartel (menu Governo) ou, com o quartel pronto, pagar o soldo no orçamento (aba Políticas).

**Mudou**
- O aviso de golpe a caminho diz o que fazer: construir o quartel ou aumentar o soldo.

## 12.0.2 (31/10/2026)

**Mudou**
- Cidade grande engasga menos na virada do dia: numa cidade de 37 mil habitantes o cálculo do dia caiu de uns 200 para uns 160 ms, e o pior quadro de 203 para 152 ms. A cobertura dos serviços nas células só é refeita quando muda rua, célula ou prédio de serviço, e cada serviço só mede quem está ao alcance dele. O resultado do jogo é o mesmo.

## 12.0.1 (31/10/2026)

**Mudou**
- O aterro guarda sete vezes e meia mais lixo (150 mil): numa vila de mil pessoas ele dura uns três anos, não cinco meses.
- A reciclagem tira 600 por dia (era 120).
- O lixo levado para fora custa 0,8 por unidade (era 4): ainda sai mais caro que ter aterro, mas não custa mais que o imposto do prédio.

**Novo**
- Aviso no painel quando o lixo coletado vai para fora (quanto por dia e quanto custa no mês) e quando o aterro está a menos de 30 dias de encher.

**Corrigido**
- No Normal, uma cidade jogada com cuidado falia no primeiro ano porque o aterro enchia em meses e o lixo para fora comia o caixa.

## 12.0.0 (31/10/2026)

**Novo**
- Tela de criação do mundo: "Cidade nova" agora abre uma tela para escolher o nome da cidade, a semente (sortear e copiar), o tamanho do mapa (3 x 3, 5 x 5 ou 7 x 7 terrenos), o relevo (normal, planície, montanhoso, com rio, com lagos), a quantidade de recursos, a duração do dia, a parte da noite, a chuva, a neve, a dificuldade (com o Personalizado, número por número) e o modo carreira ou sandbox.
- Prévia do mapa na própria tela, gerada a partir da semente e atualizada quando as opções mudam; clique num terreno da prévia para começar a cidade nele.
- A cidade pode começar em qualquer terreno da grade: o planalto, a rodovia de fora e a câmera vão para ele.
- Tudo isso fica salvo no mundo.

## 11.3.0 (31/10/2026)

**Novo**
- Dificuldade do mundo: Fácil, Normal e Difícil mexem na receita dos impostos, na chegada e na saída de moradores, no custo de obra e de manutenção, no dinheiro do começo, no preço dos terrenos, em quanto a felicidade e a aprovação reagem, em quando a revolta começa e nos juros do banco.
- Modo sandbox, com chaves separadas: dinheiro infinito, tudo liberado, todos os terrenos, sem revolta nem fim de jogo, e clima e hora na mão (botão "Clima e hora" ao lado de Mapas).
- A pausa mostra a dificuldade, o modo e a semente do mundo.
- A dificuldade e o modo ficam no save; save antigo abre como Normal e carreira.

## 11.2.0 (31/10/2026)

**Novo**
- Avisos na tela quando a energia ou a água faltam ou passam de 90% da capacidade, quando não tem tratamento de esgoto e quando uma zona tem demanda mas nenhum lote livre.
- Embaixo das barras de demanda, a zona ainda travada e o que falta para liberar.
- Aviso quando a avenida libera, com 1000 habitantes.

**Mudou**
- A subida de nível tem freio: um nível por vez, pelo menos 40 dias em cada nível, uma subida a cada 15 dias num mesmo quarteirão e no máximo 2% dos prédios da cidade por dia. O bairro não vira torre de uma vez.
- Prédio só sobe de nível e só nasce se a rede tem energia e água sobrando para ele.
- O nível máximo cresce com a cidade: nível 2 no Povoado, 3 na Cidade, 4 na Cidade média e o 5 (arranha-céu) só na Metrópole. A Torre passou a ser nível 4.
- O valor que um serviço dá ao terreno cai aos poucos com a distância, em vez de ser igual no alcance todo.
- A cidade cresce mais espalhada: lugar já denso atrai menos prédio novo, e na borda nascem mais casas baixas.
- Quem perde a casa numa reconstrução procura outra antes de quem chega de fora, de qualquer classe se não houver da dele.
- Escritório libera no Bairro (800 habitantes); enquanto está travado, a demanda dele passa para o comércio e a indústria.
- Avenida libera com 1000 habitantes.
- As minas, madeireiras e poços duram dez vezes mais.
- O dia dura o dobro, com a noite em um terço do ciclo, e chove metade do que chovia.

**Corrigido**
- Depois de pôr os serviços do bairro, centenas de prédios subiam no mesmo dia, a energia estourava e a cidade perdia metade dos moradores.
- Com a energia no limite, nasciam prédios demais no mesmo dia e os últimos eram abandonados, num vai e vem sem fim.

## 11.1.0 (31/10/2026)

**Novo**
- Painel do sinal: escolha Sinal no menu Trânsito e clique num cruzamento com sinal; embaixo do menu aparecem o ciclo e o verde de cada fase, com botões para mudar o ciclo, puxar o verde para uma fase ou voltar ao automático. O cruzamento escolhido fica marcado com um anel.

**Corrigido**
- Numa grade feita rua por rua, a rua feita por último ficava quase sem lote no meio do quarteirão. Agora cada pedaço do quarteirão fica com a rua mais perto, e a mesma grade comporta bem mais prédios (no teste do bairro inicial, 125 em vez de 96).
- No monitor em pé, as listas dos condomínios e das linhas de ônibus espremiam o texto contra os botões (o da linha ficava cortado); os botões foram para baixo do texto.
- Com Sinal, Pare ou outro controle de cruzamento escolhido, a dica embaixo da barra mostrava "(agora: )" vazio quando o mouse não estava num cruzamento.

## 11.0.0 (31/10/2026)

**Novo**
- Menu Governo com prefeitura, banco, quartel e tribunal. Eles liberam partes do jogo: a prefeitura libera a troca de governo, as políticas e os impostos extras; o banco, os empréstimos; o quartel, o exército; o tribunal, a cadeia.
- Empréstimos: na aba Banco do Orçamento, três ofertas com valor, prazo e juros. O dinheiro entra na hora, a parcela sai todo mês e dá para quitar antes.
- Pedágio, no menu Trânsito: uma cabine num trecho de rua. Quem passa para, paga e espera a vez, e a fila pode engarrafar. Cada motorista decide se compensa pagar pelo valor do tempo dele: quem tem mais dinheiro paga, os outros dão a volta quando dá.
- Condomínio, no menu Zoneamento: arraste a área e ele ganha muro, com portaria onde a rua entra. Dentro só mora classe média e alta; a mensalidade paga segurança e coleta próprias, e a cidade cobra imposto sobre ela. A rua de dentro não serve de passagem para quem é de fora.
- Painel dos condomínios embaixo do menu Zoneamento: tamanho, domicílios, mensalidade e se ela paga a segurança, com botões para mudar a mensalidade e tirar.
- No Resumo do Orçamento: pedágios, imposto sobre condomínios e parcelas de empréstimo.
- Comandos de console `quadra.Pedagio`, `quadra.Emprestimo` e `quadra.Condominio`.

**Mudou**
- Governo, políticas, exército e impostos extras começam travados em partida nova, e o Orçamento diz o que falta. Save antigo continua com tudo liberado.
- A cadeia agora pede um tribunal.

**Corrigido**
- Uma casa podia nascer de outra classe que a sorteada quando nenhum tipo dela cabia no valor do lugar.
- Abrir um save antigo depois de jogar outra partida trazia junto a tarifa de ônibus, as faixas de imposto por educação e o imposto do condomínio da partida anterior.

## 10.0.0 (30/10/2026)

**Novo**
- Idade e educação: cada casa sabe quantos moradores tem de cada idade (criança, jovem, adulto, idoso) e de cada estudo (sem estudo, fundamental, médio, superior, pós). Gente nasce, envelhece e morre.
- Escolas: fundamental, ensino médio, faculdade e universidade (só ela forma pós), cada uma com vagas de aluno e alcance pelo caminho das ruas. Quem tem idade e vaga estuda e se forma com o tempo.
- Escolas particulares nascem sozinhas onde há criança sem vaga e família que pode pagar; dá para desapropriar pagando indenização.
- Cemitério: quem morre precisa de lugar; sem lugar, a cidade fica menos feliz.
- Emprego pede estudo: cada vaga tem o estudo mínimo, e a vaga sem gente qualificada fica aberta. Indústria e escritório rendem mais com gente mais estudada.
- Quem tem faculdade e não acha vaga do nível dele vai embora com o tempo.
- Imposto por educação: no Orçamento, cinco faixas por estudo no lugar das três de renda. Imposto baixo num nível faz mais gente estudar até ele.
- Menu Educação com o painel da educação da cidade e das escolas particulares.
- Mapas novos: educação de quem mora, alcance de cada etapa de escola e vagas abertas.

**Mudou**
- A renda de cada casa acompanha o estudo de quem mora nela.

## 9.0.0 (30/10/2026)

**Novo**
- Ônibus. Ponha uma garagem, pontos nas calçadas e desenhe a linha clicando nos pontos na ordem; os ônibus saem da garagem com a cor da linha, fazem ida e volta, param nos pontos, levam e trazem gente.
- Agora cada viagem escolhe como ir: perto, a pé; longe, de carro (quem tem) ou de ônibus, pelo que sair mais barato e rápido. Quem não tem carro e mora longe de um ponto com linha às vezes não chega ao trabalho, e a cidade perde com isso.
- Painel das linhas, embaixo do menu Transporte: ônibus, intervalo entre eles, passageiros, receita, custo, lotação e quem está esperando, com botões para pôr ou tirar ônibus e apagar a linha.
- Ônibus cheio deixa gente no ponto, e quem espera demais desiste.
- Tarifa e custo dos ônibus no orçamento do mês.
- Mapa dos pontos de ônibus: onde dá para ir a pé até uma linha.

**Mudou**
- O menu Transporte externo virou Transporte, com o ônibus junto do heliporto, do trem, do porto e do aeroporto.
- Carro comum não aparece mais com cara de ônibus: ônibus na rua agora é só o de linha.

**Corrigido**
- As pás da usina eólica apareciam soltas ao lado da torre.

## 8.0.0 (30/10/2026)

**Novo**
- Comércio por tipo: mercadinho, farmácia, restaurante, academia, posto de gasolina e shopping, além da loja, do mercado, do supermercado e do centro comercial. Cada tipo nasce onde moram os clientes dele (o restaurante perto da classe média e da alta, o mercadinho perto da baixa), e menos onde já tem outro igual. Posto, supermercado e shopping só nascem na avenida.
- Hospital, para atender longe e muita gente (o posto de saúde continua).
- Cadeia: aumenta quanto as delegacias em volta atendem.
- Usinas a carvão (barata e suja), solar (cara e limpa) e eólica (limpa, mas barulhenta). A usina de antes é a usina a gás.
- Tratamento de esgoto, uma rede como a da água. Sem esgoto, o prédio polui e quem mora fica menos feliz.
- Aterro sanitário e centro de reciclagem: o lixo da coleta vai para a reciclagem e depois para o aterro, que enche. Lixo sem destino vai para fora e custa todo mês.
- Parque e praça (felicidade e valor do terreno), correios (escritório só passa do nível 2 com correio perto) e biblioteca.
- Mapas novos: esgoto, parques e praças, correio e biblioteca.
- Desenho próprio para as usinas, o esgoto, o hospital, o aterro, o parque, a praça e o posto de gasolina, e ícones para todos os prédios novos.

**Mudou**
- Os serviços atendem pelo caminho das ruas, não mais em linha reta: um bairro sem ligação (do outro lado do rio, por exemplo) não é atendido, mesmo colado.
- A usina a gás polui um pouco e faz um pouco de barulho.

## 7.0.0 (30/10/2026)

**Novo**
- Três classes de morador: baixa, média e alta. Cada casa é de uma classe, e onde cada uma mora sai do lugar: a baixa fica perto da indústria e do terreno barato, a alta procura valor, serviço e ar limpo e foge do barulho e da fábrica.
- Zona de escritório (liberada no marco Cidade), com vagas para a classe média e a alta.
- Emprego por classe: ninguém pega vaga acima da sua classe. O painel de cima mostra quantos de cada classe moram na cidade e quantos têm carro.
- Prédios do nível 1 ao 5 para cada classe: da cabana à casa popular, conjunto habitacional e conjunto grande; da casa ao prédio alto; da casa de alto padrão à mansão com piscina, à torre residencial e ao arranha-céu. Escritório da sala comercial à torre corporativa.
- Subir de nível agora pode juntar os lotes do lado e reconstruir maior. Quem morava procura outra casa da mesma classe.
- O marco da cidade decide até que nível os prédios sobem e em que nível alguns já nascem.
- Mapas novos: classe de quem mora, nível dos prédios e ruído.
- Barulho: trânsito, indústria e comércio fazem ruído, que espalha e some aos poucos.

**Mudou**
- O que é liberado (estradas, prédios públicos, zonas e políticas) passou a ter um motor só, por marco, população, prédio funcionando e governo. Nada muda no que já existia, e um save antigo mantém o que tinha liberado.
- As três faixas do imposto de renda agora são as três classes (antes eram os níveis 1, 2 e 3 dos prédios).
- A felicidade de cada casa usa o desemprego da classe de quem mora.

## 6.0.0 (30/10/2026)

**Novo**
- Vias novas no menu Estradas: rua de mão única, avenida larga (três faixas e canteiro), rodovia urbana, rampa, via de serviço e calçadão (só pedestre e serviço público). A rodovia, a de fora e a urbana, só aceita ligação por rampa no meio.
- Categoria Trânsito: inverter o sentido da mão única, faixa de pedestres (no cruzamento ou no meio da quadra) e o controle do cruzamento: sinal, pare, dê a preferência, rotatória pequena, média ou grande, nenhum ou automático.
- O cruzamento ganha controle sozinho pelo tipo das vias: avenida com avenida vira sinal, rua chegando em avenida ganha pare, rampa ganha dê a preferência. Sem controle, vale a regra da direita.
- Semáforo de verdade: poste com a luz trocando de verde para amarelo e vermelho, tempo calculado pelo movimento de cada lado. Pelo console dá para fixar o tempo (`quadra.Sinal`).
- Pedestres de verdade na simulação: saem de casa, andam na calçada, atravessam na faixa, no sinal ou em rua calma, e o carro espera quem está atravessando.
- Ambulância, viatura, caminhão de lixo e caminhão de bombeiro saem dos prédios de serviço e andam no trânsito.
- Categoria Bairro: arraste um retângulo e o jogo desenha o bairro inteiro em grade, quarteirões longos, radial, orgânico ou com ruas sem saída. No painel: tamanho do quarteirão, via principal, via local, giro e zonear junto. A prévia mostra o custo e o que não dá para construir em vermelho; "Desfazer o último bairro" devolve o dinheiro.
- Pista com marcações: linha do meio, tracejado entre faixas, setas na mão única, canteiro com meio-fio e faixa de pedestres.

**Mudou**
- A rota dos carros respeita o sentido das vias, quem pode passar em cada uma, a espera em cada cruzamento e o pedágio (que chega no M18). Não tem mais meia-volta no meio do cruzamento.
- A barra de construção tem dez botões (teclas 1 a 9 e 0): Selecionar, Demolir, Estradas, Trânsito, Bairro, Zoneamento, Utilidades, Transporte externo, Terrenos e Serviços.

**Corrigido**
- No monitor em pé a barra com os dez botões cabe inteira.

## 5.2.0 (30/10/2026)

**Novo**
- Atalho do Quadra no Menu Iniciar, com o ícone dos quatro quarteirões.
- Velocidade honesta: quando a cidade é grande demais para a velocidade pedida, o botão mostra a de verdade, por exemplo "50x (real 18x)".

**Mudou**
- Clicar numa categoria da barra faz o mesmo que a tecla dela: já pega o último tipo usado ali e abre o submenu. Clicar de novo na categoria aberta só fecha o submenu.
- No monitor em pé a barra de construção fica sempre numa fileira só: os botões dividem a largura por igual e o nome quebra em duas linhas; em idioma de palavra longa (alemão, russo) ficam só os ícones, com o nome ao parar o mouse em cima.

## 5.1.1 (30/10/2026)

**Corrigido**
- Os botões da HUD voltaram a responder ao clique. A camada dos menus (pausa, configurações) ficava por cima da tela inteira mesmo fechada e engolia o clique; só o teclado funcionava.

## 5.1.0 (30/10/2026)

**Novo**
- HUD nova, azul-marinho e arredondada: painéis com cantos largos, botões em pílula e a tecla de cada ação escrita num selo ao lado do botão.
- Tudo da HUD funciona com clique: botões de Info (F3), Foto (F9), Gráficos (F10) e Menu (Esc) embaixo da data; o botão Mapas abre a lista de todos os mapas para escolher direto; a legenda do mapa troca de mapa e fecha pelos botões dela; o submenu de construção e o painel de gráficos fecham clicando.
- Menu principal com arte: uma foto da cidade no fim da tarde tirada pelo próprio jogo em path tracing (uma para monitor deitado, outra para monitor em pé), a marca do Quadra e o nome grande.
- Velocidades 10x, 20x e 50x, nos botões e no = e -.

**Mudou**
- As teclas 1 a 8 seguem a ordem da barra de construção: 1 Selecionar, 2 Demolir, 3 Estradas, 4 Zoneamento, 5 Utilidades, 6 Transporte externo, 7 Terrenos, 8 Serviços. Numa categoria, a tecla pega o último tipo usado nela e abre o submenu. Quem tinha trocado as teclas antigas de ferramenta volta ao padrão só nelas.
- A cidade começa com $ 150.000 (era $ 70.000).
- Nas velocidades altas a simulação usa no máximo 6 ms por quadro: na cidade grande o 50x anda o quanto o PC aguenta, sem derrubar o fps.

## 5.0.0 (30/10/2026)

**Novo**
- Dia e noite: o sol anda (um dia de luz leva uns 8 minutos em 1x), a lua aparece de noite, as janelas acendem e a rua ganha poste com luz no asfalto. De madrugada sai menos carro e menos gente.
- Prédios desenhados por uma gramática de formas: casa com telhado de duas águas, varanda e garagem; prédio com recuo, varandas e caixa d'água; torre com pódio; loja com toldo e letreiro; mercado e shopping com estacionamento; galpão, fábrica com chaminé e tanques; fazenda com lavoura e silo; madeireira, mina e poço de petróleo. Cada prédio sai diferente, sempre igual no mesmo lugar.
- Janelas com sala por dentro (aparece o chão, o fundo e as paredes conforme o ângulo); de noite só acendem nos prédios com energia.
- Florestas e árvores soltas pelo mapa, de quatro espécies (ipê, mangueira, pinheiro e palmeira), onde o terreno tem madeira. Estrada e zona nova derrubam só as árvores do caminho.
- Carros de três carrocerias, picape, moto com piloto, caminhão e ônibus, com rodas girando, vidro, farol e lanterna acesos de noite.
- Pedestres andando nas calçadas das ruas com prédio, com camisa, calça e pele variadas.
- Clima: tempo limpo, nublado, chuva, tempestade com raio e trovão, neblina e neve. O chão molha e seca, a neve cobre o chão e os telhados e derrete devagar, e na neve e na chuva forte o trânsito anda mais devagar. Neve só no inverno.
- Som ambiente em camadas que mudam com o zoom, o que tem em volta, a hora e o tempo: cidade, indústria, campo, grilos de noite, chuva e vento.
- Música composta pelo próprio jogo: oito faixas (manhã, dia, tarde, noite, madrugada, chuva, neve, tempestade) que trocam suave conforme a hora e o tempo.
- Ultra no painel de gráficos: reflexos com ray tracing. F9 tira uma foto em path tracing.
- `Data/assets.json`: dá para trocar qualquer carro, árvore, prédio ou música gerado por um asset de fora sem mexer no código.

**Mudou**
- O vidro das janelas fica liso (reflete com o Ultra); a oclusão de ambiente usa um nível só, sem diferença na tela e mais leve.

## 4.1.1 (30/10/2026)

**Corrigido**
- A água dos rios e lagos não aparece mais em ladrilhos: a cor e o nível mudam suaves, com espuma na margem.
- No monitor em pé, a barra de construção quebra em duas fileiras em vez de sair da tela, e a régua de escala fica acima dela.
- A lista de políticas do orçamento rola dentro da janela em vez de passar da tela.
- O aviso de agitação diz "amanhã" em vez de "em uns 1 dias".
- Vila pequena não entra mais em revolta: a agitação só cresce a partir de mil moradores, e o desemprego pesa na felicidade até um limite (um bairro novo, só de casas, não fica com felicidade zero).

## 4.1.0 (29/10/2026)

**Novo**
- Transporte externo na barra de baixo: heliporto, estação de trem, porto (na beira de rio ou lago) e aeroporto. Cada um traz mais gente e leva mais carga por dia.
- Migração: a cidade só recebe gente pelas conexões (a rodovia de fora e o transporte externo), e só se tiver casa, emprego e gente feliz. Cidade infeliz ou sem emprego perde moradores.
- O HUD mostra quantos chegaram e saíram no dia, e avisa quando ninguém chega por falta de conexão.

**Mudou**
- As casas não enchem mais sozinhas: ligar o bairro na rodovia passa a ser o primeiro passo.

## 4.0.0 (29/10/2026)

**Novo**
- Felicidade de quem mora e aprovação do governo, no canto de cima e em dois mapas novos no M.
- Governo: república ou ditadura, na aba Políticas do orçamento. Cada um permite políticas diferentes e reage de um jeito à insatisfação.
- Nove políticas com custo por mês e efeito de verdade: menos poluição, mais felicidade, mais demanda de comércio, mais receita, repressão e outras.
- Exército com verba por nível: reprime revolta, mais forte na ditadura, mas custa aprovação. Mal pago, pode dar golpe.
- Revolta: com a aprovação baixa por muito tempo vêm protesto e greve, cada um com aviso, som e os dias que faltam; se nada mudar, o governo cai e o jogo acaba.
- Impostos novos: por faixa de renda (pelo nível da casa), tarifa de importação e imposto de exportação.

## 3.0.0 (29/10/2026)

**Novo**
- O mapa agora é dividido em 25 terrenos. A cidade começa com o do meio e compra os vizinhos pela barra de baixo, em Terrenos. Cada compra fica mais cara, e o tamanho da cidade diz quantos terrenos ela pode ter.
- Cada terreno tem um jeito: planície fértil, serra com minério, mata, bacia de petróleo ou misto, e um vilarejo plano no meio.
- Indústria pintada em cima de recurso vira fazenda, madeireira, mina ou poço de petróleo. Minério e petróleo acabam; madeira volta devagar; a terra perde fertilidade com poluição.
- Rodovia saindo da cidade até a borda do mapa. Por ela entra o que a indústria precisa e sai o que sobra, até a capacidade dela.
- No orçamento: receita de exportação, o que se perdeu por falta de insumo, e quanto entrou, saiu e ficou parado na rodovia.
- Mapa de terrenos no M: seus, os que dá para comprar agora e os outros.
- Quatro marcos novos: cidade média, cidade grande, metrópole e capital.

**Mudou**
- Estrada e zona só dentro dos terrenos da cidade.
- A indústria rende menos sem insumo; ligar a cidade na rodovia passa a importar.

## 2.0.0 (29/10/2026)

**Novo**
- Terreno de verdade: cada cidade nova nasce num mapa diferente, com morros, vales, rios e lagos. O centro é sempre um planalto seco e quase plano para começar. Salvar guarda o mapa inteiro.
- Estradas sobem e descem o relevo. Morro íngreme demais para o tipo de via é recusado na prévia com o motivo (a rua aceita até 10% de rampa, a avenida 7%).
- Pontes automáticas sobre rio, lago e vale fundo, com pilares. Custam bem mais por metro, e a prévia mostra quantos metros de ponte a estrada vai ter.
- Onde a estrada passa acima do chão aparece o aterro com parede.
- Água com cor mais escura no fundo, ondas e espuma na margem.
- Cinco mapas novos no M: fertilidade, madeira, minério, petróleo e água subterrânea, para escolher onde a cidade cresce.

**Mudou**
- Lote íngreme demais ou na água não aparece; prédio em declive ganha base do lado da descida.
- A câmera acompanha a altura do chão e não entra nos morros.
- O cursor e a régua de escala medem no relevo.

## 1.9.0 (29/10/2026)

**Novo**
- O jogo fala dez idiomas: português do Brasil, inglês, espanhol, francês, alemão, italiano, japonês, coreano, chinês simplificado e russo. A troca é na hora, em Configurações, aba Idioma; o padrão é o idioma do Windows. As traduções foram feitas por IA e não foram revisadas por quem fala a língua.
- Barra de construção embaixo da tela: Selecionar e Demolir, depois Estradas, Zoneamento, Utilidades e Serviços. Cada categoria abre os tipos com ícone, nome e custo; o que ainda está bloqueado aparece apagado com o marco que libera. As teclas de antes continuam valendo.
- Curva como botão no submenu de Estradas.
- Orçamento numa janela com abas: Resumo (receita, manutenções, trânsito e saldo), Impostos (imposto de cada zona) e Políticas (chega numa próxima versão).
- Câmera com inclinação própria, de quase deitada a quase de cima: botão do meio arrastando na vertical, ou Page Up e Page Down. A câmera não entra no chão.
- Configurações com as abas Vídeo, Áudio (com o volume da música, que chega depois), Idioma, Câmera e Controles.

**Mudou**
- O zoom não muda mais a inclinação da câmera.
- Números, dinheiro e datas seguem o idioma escolhido.

**Corrigido**
- Nenhum texto fica cortado em botão ou janela, em nenhum dos dez idiomas, no monitor largo e no monitor em pé.

## 1.8.0 (29/10/2026)

**Novo**
- O save guarda a cidade inteira: estradas, zonas, prédios, economia (impostos, meses no vermelho), trânsito, poluição, valor do terreno e marcos. Save feito até a versão 1.7.0 ainda abre, com a data e o dinheiro e a cidade vazia. Save de outro tamanho de mapa ou com tipo que não existe mais é recusado sem estragar a partida aberta.
- Menu principal ao abrir o jogo: cidade nova, carregar, configurações, sair.
- Pausa no Esc (quando não há nada pela metade): continuar, salvar, carregar, configurações, menu principal, sair do jogo. Com qualquer menu aberto o tempo para.
- Telas de salvar e carregar: lista dos saves com a data da cidade, o dinheiro, a versão e quando foi salvo; apagar pede confirmação.
- Configurações em abas: gráficos, áudio (volume geral, efeitos, ambiente, interface), câmera (velocidade de movimento, giro e zoom) e teclas (trocar qualquer tecla, restaurar o padrão). Tudo gravado em arquivo.
- Gráficos: resolução da tela (tela cheia e janela) e desfoque de movimento, desligado por padrão.
- Sons: clique, construir, demolir, recusa, marco alcançado e um ambiente de cidade em laço. Todos gerados por código.
- Visual novo do HUD e dos menus, cor de papel com rótulos de planta, e uma régua de escala embaixo à esquerda que acompanha o zoom.

**Mudou**
- Esc agora cancela o que está pela metade, depois volta para selecionar, fecha o painel de gráficos e, sem mais nada, abre a pausa. O botão direito continua só cancelando.
- No monitor em pé a data desce para baixo do caixa e a régua sobe acima das ferramentas.
- Os nomes das teclas aparecem em português.

**Corrigido**
- Trocar a profundidade das zonas no `zonas.json` e recarregar os dados agora refaz as faixas que já existem.
- O aviso de simulação atrasada do F3 não pisca mais a cada engasgo.
- Clicar com a prévia vermelha (estrada ou prédio público que não cabe) agora toca o som de recusa.

## 1.7.0 (29/10/2026)

**Novo**
- Marcos de população: a partida começa como Vila, só com rua, usina e estação de água. Com 300 habitantes vira Povoado (coleta de lixo e posto de saúde), com 800 Bairro (delegacia e bombeiros), com 2.000 Cidade (avenida). O que ainda está bloqueado não aparece nas ferramentas; o topo mostra o marco atual e o próximo, e um aviso aparece quando um marco novo chega. Marco alcançado não volta, mesmo que a cidade encolha.
- Poluição: indústria (e um pouco o comércio) polui todo dia; a poluição espalha para os lados e some aos poucos.
- Valor do terreno: sobe com cada serviço que chega ao lugar (polícia, bombeiros, saúde, lixo) e cai com a poluição.
- Prédios sobem de nível: com valor alto, energia e água por 10 dias seguidos, a casa vira casa de dois andares, o sobrado vira prédio baixo, a loja vira loja de dois andares, a oficina vira fábrica pequena, e assim até o nível 3 (torres, centro comercial, complexo industrial). Com valor baixo por 20 dias, descem um nível.
- Mapas (tecla M ou botão Mapas): valor do terreno, poluição, alcance de cada serviço, energia, água e trânsito (as ruas pintadas de verde a vermelho pela ocupação). Com um mapa ligado, as células das zonas somem para o chão aparecer; a legenda fica embaixo à direita.
- Selecionar mostra o nível do prédio e o valor do terreno dele.
- Comandos de console `quadra.Populacao` (mostra os marcos; com um número, conta como se a cidade já tivesse chegado lá) e `quadra.Overlay <mapa>`.

## 1.6.0 (29/10/2026)

**Novo**
- Trânsito: carros andam pelas ruas, cada um levando um grupo de pessoas de casa para o trabalho ou para as compras. Andam pela direita, uma fila por faixa (a avenida tem duas por sentido), freiam para não bater no da frente e param antes do cruzamento esperando a vez.
- Cruzamento com vazão limitada: passa um tanto de carros por segundo, a avenida tem preferência sobre a rua, e quem espera há muito passa na frente para a rua pequena não ficar presa. Carro parado tempo demais desiste da viagem, então nada trava para sempre.
- Rotas pelo caminho mais rápido, desviando das ruas congestionadas. Demolir ou cortar uma rua faz os carros recalcularem o caminho; quem estava no trecho demolido sai da rua.
- O trânsito pesa no bolso: vaga cujo trabalhador não chega a tempo não rende imposto, e o comércio perde também os clientes que não chegam. O orçamento mostra quanto foi perdido no trânsito e quantos chegam ao trabalho a tempo.
- Comandos de console `quadra.Veiculos` (solta carros de teste) e `quadra.Rota` (calcula e desenha a rota entre dois pontos); o F3 mostra carros, velocidade média, chegadas, atrasos e desistências.

**Corrigido**
- Cidade grande engasgava uma vez por dia do jogo (uns 65 ms parados): o cálculo de energia e água comparava cada prédio com cada usina. Agora cada prédio disputa as usinas mais perto, e quem fica sem tenta as mais longe que ainda têm sobra; ficou 4 vezes mais rápido.

## 1.5.0 (29/10/2026)

**Novo**
- Painel de gráficos (F10 ou botão ao lado da data): tela cheia sem borda, tela cheia ou janela; qualidade geral, sombras, pós-processamento, texturas e efeitos (de baixa a cinemática); suavização (desligada, TSR ou NVIDIA DLSS); resolução (nativa, qualidade, equilibrado, desempenho, ultra desempenho); geração de quadros; NVIDIA Reflex; VSync; limite de fps. A escolha fica salva para a próxima vez.
- NVIDIA DLSS e DLAA (DLSS na resolução nativa). Numa placa RTX o jogo abre em DLAA; sem RTX, ou sem os plugins da NVIDIA instalados, em TSR.
- Geração de quadros do DLSS: 2x nas RTX 40; 3x a 6x e dinâmica nas RTX 50. Onde a placa não aceita, a opção aparece travada com o motivo (na RTX 3060, "precisa de RTX série 40 ou 50"). Ligar a geração de quadros liga o Reflex junto.
- Comando de console `quadra.Graficos`, e o painel do F3 mostra o que o motor recebeu.

**Mudou**
- O `jogar.bat` não força mais tela cheia: o modo de tela vem do painel de gráficos.

## 1.4.0 (29/10/2026)

**Novo**
- Energia e água: usina e estação de água (ferramenta Serviços, tecla 5) atendem os prédios ligados a elas pela estrada, do mais perto para o mais longe, até a capacidade. Rua solta, sem ligação com a usina, fica sem nada; ligar a rua leva o serviço, cortar tira.
- Prédio novo só cresce onde a rede da rua tem energia e água sobrando. Sem usina e sem estação, a cidade não sai do chão.
- Abandono: prédio sem energia ou sem água por 10 dias é abandonado (fica cinza-escuro, os moradores vão embora e ele para de pagar imposto); abandonado por mais 20 dias, some. Antes disso o prédio puxa para o laranja (sem energia) ou para o azul (sem água).
- Delegacia, quartel de bombeiros, posto de saúde e coleta de lixo cobrem os prédios num raio em linha reta, do mais perto para o mais longe, até a capacidade. Por enquanto a cobertura só aparece (no Selecionar e no console); ela passa a valer para o valor do terreno e para os prédios subirem de nível no M6.
- Ferramenta Serviços (tecla 5): R troca o prédio, a prévia mostra onde ele fica (azul pode, vermelho não, com o motivo) e, nos serviços, o anel do raio. O prédio público ocupa as células na beira da rua, e elas perdem a zona; o pincel de zona passa por cima sem derrubar.
- Demolir também demole prédio público, devolvendo metade do custo.
- Selecionar mostra o uso da usina e da estação, quantos prédios cada serviço atende e, num prédio comum, há quantos dias está sem energia ou água e que serviços o cobrem.
- O orçamento ganhou a linha da manutenção dos serviços; o painel do F3 mostra uso e capacidade de cada serviço, redes de estrada e abandonados.
- Comandos de console `quadra.Servico` e `quadra.Cobertura`; `quadra.Demolir` também derruba prédio público.

## 1.3.1 (29/10/2026)

**Mudou**
- O imposto agora vai de -30% a 99%. Imposto negativo é subsídio: a cidade paga para morarem e trabalharem nela (a receita da zona vira despesa e a demanda sobe). Imposto lá em cima arrecada muito e zera a vontade de gente nova chegar; quem já mora fica pagando.

## 1.3.0 (29/10/2026)

**Novo**
- População: as casas enchem de moradores aos poucos, parte deles trabalha, e os empregos das lojas e indústrias são preenchidos por eles. O topo mostra a população e quantos empregos estão ocupados.
- Demanda R, C e I: três barras ao lado do dinheiro mostram o quanto a cidade quer de casa, comércio e indústria. Faltou emprego, sobe comércio e indústria e cai moradia; sobrou vaga, o contrário. Os prédios agora crescem pela demanda, não mais num ritmo fixo.
- Orçamento (tecla B ou botão): receita de cada zona no mês, imposto de cada uma com botões de menos e mais, manutenção das estradas e dos prédios, saldo do mês e do mês passado. Imposto alto derruba a demanda daquela zona.
- O saldo do mês entra no caixa na virada do mês. Com o caixa negativo não dá para construir; três meses seguidos no vermelho e a cidade quebra: aparece o aviso, o tempo para, e é preciso carregar um save.
- Comandos de console `quadra.Cidadaos`, `quadra.AvancarDias` e `quadra.Imposto`; o painel do F3 mostra moradores, vagas, desemprego e a demanda em números.

**Mudou**
- O dinheiro fica vermelho quando está negativo.
- A manutenção das estradas subiu (rua 0,5 e avenida 1,2 por metro por mês) para o orçamento fazer sentido.

## 1.2.0 (29/10/2026)

**Novo**
- Zonas (tecla 3): ao lado de toda estrada surgem células de zona, até quatro de fundo, que acompanham a estrada inclusive em curva. Clique e arraste para pintar um retângulo (um clique pinta uma célula); R troca entre residencial, comercial, industrial e apagar. Com a ferramenta na mão aparecem também as células ainda sem zona, e a prévia mostra quais vão mudar.
- Prédios crescem sozinhos nas zonas pintadas, de frente para a rua: casas, sobrados e predinhos nas residenciais, lojas e mercados nas comerciais, oficinas e galpões nas industriais. Por enquanto crescem num ritmo fixo por dia (a demanda de verdade chega no M3).
- Cruzar uma estrada nova por dentro de um bairro mantém a zona e os prédios que não estão no caminho; demolir uma rua leva junto as células e os prédios dela; pintar outra zona por cima de um prédio derruba o prédio.
- Selecionar mostra a zona da célula e, em cima de um prédio, o tipo, os domicílios e as vagas.
- Comandos de console `quadra.Zona` e `quadra.CrescerPredios`; `quadra.ValidarGrafo` confere também zonas e prédios, e o painel do F3 mostra células e prédios por zona.

**Mudou**
- A tecla R virou "próximo tipo": troca o tipo de estrada na ferramenta de estrada e a zona na ferramenta de zona.
- O `preparar.ps1` não mostra mais as linhas inofensivas da Unreal procurando programas de análise (aqProf, Vtune, Pix), que pareciam erro, e avisa para fechar o editor ou o jogo antes de compilar.

## 1.1.0 (29/10/2026)

**Novo**
- Estradas (tecla 2): clique e arraste para desenhar, ou clique no começo e no fim, e a próxima continua de onde a anterior parou. Antes de confirmar aparece a estrada fantasma em azul, com comprimento e custo, ou em vermelho, com o motivo da recusa.
- Dois tipos, rua e avenida (tecla R troca), e curvas (tecla C: clique no começo, no ponto para onde a curva puxa e no fim).
- Cruzamentos automáticos: estrada que cruza ou encosta em outra corta as duas e cria o cruzamento, com o asfalto fechando a esquina. A ponta encaixa em cruzamento ou estrada perto do mouse, e o resto encaixa na grade.
- Regras que recusam com motivo: ângulo fechado demais, trecho curto ou longo demais, cruzamento colado em outro, estrada passando por cima ou colada em outra, falta de dinheiro.
- Demolir (tecla 4): a estrada sob o mouse fica vermelha e mostra quanto volta para o caixa (metade do custo); segurando e arrastando, demole várias. Duas retas iguais que ficam alinhadas viram uma só.
- Selecionar mostra o tipo e o comprimento da estrada sob o mouse.
- Comandos de console `quadra.Estrada`, `quadra.Demolir`, `quadra.ValidarGrafo` e `quadra.DesenharGrafo`, e o painel do F3 mostra nós, trechos e quilômetros de estrada.

**Mudou**
- Botão direito e Esc primeiro cancelam a estrada pela metade; só sem nada pela metade voltam para Selecionar.

## 1.0.0 (29/10/2026)

**Novo**
- Primeira versão que abre: mapa plano de 8 x 8 km com grade de 8 m, sol e céu.
- Câmera de cima: anda com teclado e com o mouse na borda, gira com Q/E ou com o botão do meio, zoom pela roda com limites; a inclinação acompanha o zoom.
- Tempo da cidade em passo fixo, com pausa, 1x, 2x e 4x (botões no canto e teclas espaço, = e -).
- Painéis no topo (dinheiro, população, data, velocidade) e barra de ferramentas embaixo, presos nos cantos: funcionam no ultrawide e no monitor em pé.
- Ferramentas selecionar, estrada, zona e demolir (teclas 1 a 4). Por enquanto elas só trocam de modo e mostram a célula sob o mouse; estrada e demolir chegam no M1, zona no M2.
- Painel de números da simulação no F3 e comandos de console `quadra.*` (dinheiro, velocidade, estado, salvar, carregar, recarregar dados).
- Salvar e carregar a partida (por enquanto, data, velocidade e dinheiro).
- Tudo que é número de jogo fica nos arquivos de `Data/`, e erro de digitação neles aparece na tela dizendo o arquivo e o campo.

## 0.1.0 (29/10/2026)

**Novo**
- Plano do jogo: design técnico (`docs/DESIGN.md`) e marcos de M0 a M7 (`docs/ROADMAP.md`), esperando aprovação. Ainda não tem nada jogável.
