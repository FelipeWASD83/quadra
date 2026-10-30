# Gera a arte do menu principal: o proprio jogo, escondido, monta um bairro no
# fim da tarde e tira a foto em path tracing (cena de roteiro "arte"), uma larga
# para monitor deitado e uma alta para monitor em pe. Saida:
# Content\Quadra\Arte\menu-larga.png e menu-alta.png (o menu le de la; sem elas
# o fundo do menu fica liso). Precisa de placa com ray tracing e leva uns 2 min.
# Uso: powershell -ExecutionPolicy Bypass -File .\Ferramentas\gerar_arte_menu.ps1
param(
	[string]$Engine = "C:\Program Files\Epic Games\UE_5.8"
)

$fotografar = Join-Path $PSScriptRoot "fotografar.ps1"
& $fotografar -Cenas arte -Resolucoes 3440x1440,1080x1920 -Engine $Engine
if ($LASTEXITCODE -ne 0) {
	Write-Host "A arte do menu nao saiu; veja as linhas acima." -ForegroundColor Red
	exit 1
}
$arte = Join-Path (Split-Path $PSScriptRoot -Parent) "Content\Quadra\Arte"
Get-ChildItem $arte -Filter "menu-*.png" | ForEach-Object { Write-Host "   $($_.Name): $([math]::Round($_.Length / 1MB, 1)) MB" }
