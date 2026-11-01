# Perguntas para o Felipe

Decisões que o ciclo de melhoria (`CICLOS.md`) não toma sozinho. Cada uma tem
as opções, a minha recomendação e o que eu fiz enquanto ela espera (sempre o
caminho reversível mais seguro, ou outro item). Respondida, a pergunta sai
daqui e a decisão vai para o `CLAUDE.md` do projeto.

## Abertas

### P1. Espalhar o trabalho do dia por vários quadros? (ciclo 2, 31/10/2026)

**O problema:** a virada do dia roda inteira num passo só da simulação.
Numa cidade de 37 mil habitantes isso leva uns 150 ms, e a cada dia de jogo
(0,75 s em 4x) a tela engasga esse tempo. A média do fps fica acima de 60, mas
o pior 1% dos quadros passa de 200 ms. No ciclo 2 eu cortei o que dava sem
mudar o resultado (cobertura das células guardada, grade de busca), mas o
grosso que sobra é a divisão de energia e água entre os prédios, que já é
barata por prédio e cresce com a cidade.

**Opções:**

1. **Fatiar a virada do dia em fases, uma por passo** (serviços num passo,
   valor e níveis no seguinte, comércio, política, economia e educação nos
   outros). O `DESIGN.md` já previa isso ("espalhar em fatias"). Muda um
   pouco o resultado da simulação (o trânsito anda entre as fases) e o save
   passa a guardar em que fase o dia está. Uns 2 ou 3 ciclos.
2. **Rodar a simulação numa thread separada** da tela, com a apresentação
   lendo uma cópia do estado. Resolve de vez qualquer pico, mas mexe em todos
   os renderizadores e no subsistema. Bem maior, e o risco de erro de
   concorrência é real.
3. **Deixar como está** e só seguir cortando custo onde der.

**Recomendação:** a 1. É o que o projeto já planejava, cabe em poucos ciclos,
e o maior pedaço (serviços, ~70 ms) ainda pode ser dividido em dois passos
(utilidades e alcance).

**Enquanto isso:** sigo a 3 (cortes sem mudar o resultado) e passo para os
outros itens da fila.

### P2. Política de distrito sem efeito na aprovação? (revisão do ciclo 18, 01/11/2026)

Hoje, de propósito, a política ligada num distrito mexe na felicidade, na
poluição e na renda de quem está dentro, mas não na aprovação (que é da cidade
inteira). Isso abre uma brecha: Fiscalização num distrito do tamanho da cidade
dá os mesmos +6% de receita pelo mesmo preço, sem os -2% de aprovação.

**Opções:** 1) aplicar a aprovação da política proporcional à parte da
população do distrito; 2) deixar como está. **Recomendação:** a 1, porque fecha
a brecha sem tirar o sentido de ligar política só num bairro. **Enquanto
isso:** fica como está (o robô não usa distrito).

### P3. A mesma política na cidade e no distrito soma? (revisão do ciclo 18)

Ligada na cidade e também num distrito, a política soma o efeito e cobra duas
vezes (a fiscalização vira uns +12% de receita no distrito). **Opções:** 1)
no distrito, não deixar ligar o que já está ligado na cidade; 2) somar, como
hoje. **Recomendação:** a 1. **Enquanto isso:** soma.

### P4. Trocar de governo desliga as políticas dos distritos? (revisão do ciclo 18)

Trocar de governo desliga as políticas da cidade que o governo novo não
permite, mas não as dos distritos. Hoje não faz diferença (as três de
distrito valem nos dois governos), mas vira defeito se uma delas deixar de
valer em algum governo. **Recomendação:** desligar também nos distritos; é
pequeno e eu faço quando você disser, ou no primeiro ciclo que mexer em
política.

### P5. Imposto próprio das zonas de densidade (revisão do ciclo 18)

Residencial e comercial, baixo e alto, têm imposto próprio (a aba Impostos
tem 9 linhas), mas a barra de demanda delas fica escondida e mostra a da zona
de origem. Subir o imposto do Residencial não mexe no do Residencial alto.
**Opções:** 1) a zona de densidade usa sempre o imposto da origem (some da aba
Impostos); 2) deixar separado e mostrar a demanda de cada uma. **Recomendação:**
a 1, mais simples de entender. **Enquanto isso:** separado, como está.

**Respondidas em 01/11/2026:** ele delegou as cinco ("pode fazer o que você
achar melhor das decisões"). P2 a P5 feitas no ciclo 19 com as recomendações;
P1 (fatiar a virada do dia) entra a seguir.
