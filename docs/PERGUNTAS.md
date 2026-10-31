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
