# Pesquisa: DLSS no Quadra
Data: 2026-10-29 · Projeto: quadra

## Pergunta
Como pôr DLSS (e outras opções de gráficos) no Quadra, na Unreal 5.8, no PC dele (RTX 3060, Windows 11, Smart App Control ligado), sem quebrar o repositório público nem a compilação.

## Recomendação
Plugin oficial da NVIDIA para a UE 5.8 (DLSS 4.5 Plugin 8.9.0, de 16/10/2026), posto em `Plugins/DLSS` **fora do git** (1,17 GB e licença da NVIDIA, que não combina com repositório MIT). O jogo liga o DLSS pelas variáveis de console do plugin, sem depender dele para compilar: sem o plugin, a opção DLSS some do menu e sobra o TSR, que vem na Unreal. Na RTX 3060 vale DLSS Super Resolution e DLAA; Frame Generation é da série 40 em diante.

## Candidatos avaliados
- **DLSS 4.5 (plugin oficial NVIDIA para UE 5.8).** Super Resolution, DLAA, Ray Reconstruction, Reflex, NIS e Frame Generation (esta só RTX 40/50). Download direto do site da NVIDIA, sem login no teste que fiz (o link gera um token e devolve o zip). Escolhido: é o que ele pediu e roda na 3060.
- **TSR (Temporal Super Resolution).** Vem na Unreal, roda em qualquer placa, não precisa de nada. Fica como padrão e como reserva quando o plugin não estiver instalado.
- **FSR (AMD).** Também plugin separado. Não acrescenta nada numa RTX que o DLSS e o TSR já não deem. Descartado.
- **Plugin "DLSS5ForUE5" do GitHub.** Não oficial, usa DLL não oficial. Descartado.

## O que eu testei
- `curl -I` no link oficial do plugin 5.8: responde 302 para o servidor de download da NVIDIA e depois 200, `application/zip`, 1.166.608.575 bytes. Não baixei nada antes da aprovação dele.

## Riscos e o que pode dar errado
- **Smart App Control:** as DLLs que o plugin traz prontas podem ser barradas (a `nvngx_dlss.dll` é assinada pela NVIDIA; as do módulo do plugin, não sei). Saída: compilar o plugin a partir do código-fonte dele junto com o projeto, como já fazemos com os nossos módulos.
- **Modo escondido dos testes:** não sei se o DLSS liga com `-RenderOffscreen`; se não ligar, a medição com DLSS é só no jogo de verdade.
- **Repositório público:** o plugin nunca entra no git (`.gitignore`); quem clona continua compilando sem ele.
- Custo de sair: apagar a pasta `Plugins/DLSS`. O jogo volta para o TSR sozinho.

## Confirmado / inferência / incerto
Confirmado: existe o plugin oficial 8.9.0 para a UE 5.8 (página da NVIDIA, outubro de 2026, SL 2.14.16 / NGX 310.9.16); o zip tem 1,17 GB e baixa sem login; Frame Generation exige RTX 40 ou 50 (página da NVIDIA).
Inferência: as variáveis do plugin seguem o prefixo `r.NGX.DLSS.*` (era assim nas versões anteriores; confiro no código do plugin depois de baixar).
Incerto: se o SAC barra as DLLs do plugin e se o DLSS funciona no modo escondido.

## Fontes
- https://developer.nvidia.com/rtx/dlss : página oficial, link do plugin 5.8, versões do SL e do NGX, requisitos do Frame Generation.
- https://forums.developer.nvidia.com/t/nvidia-dlss-unreal-engine-plugin-archive/377564 : arquivo das versões anteriores do plugin.
- https://github.com/praveenkumarappu/DLSS5ForUE5 : o plugin não oficial descartado.
