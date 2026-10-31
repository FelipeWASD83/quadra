# Avaliação do ciclo de melhoria (docs/CICLOS.md): roda o jogador-robô em todos os cenários (sem tela), as fotos
# da cidade grande dele e o benchmark de fps nela, e grava as métricas do ciclo em docs\metricas\ciclo-NNN.json e
# .md, comparando com o ciclo anterior. Os CSV mensais, os saves e as fotos ficam em Saved\QuadraRobo\ciclo-NNN\.
# Uso: powershell -ExecutionPolicy Bypass -File .\Ferramentas\robo.ps1 -Ciclo 3 [-SoRobo] [-SemFotos]
#   -SoRobo   só a simulação (sem fotos nem fps)
#   -SemFotos pula as fotos da cidade, mas mede o fps
param(
	[Parameter(Mandatory = $true)][int]$Ciclo,
	[switch]$SoRobo,
	[switch]$SemFotos
)

[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$projeto = Split-Path $PSScriptRoot -Parent
$atual = Join-Path $projeto "Saved\QuadraRobo\atual"
$destino = Join-Path $projeto ("Saved\QuadraRobo\ciclo-{0:D3}" -f $Ciclo)
if (Test-Path $atual) { Remove-Item -Recurse -Force $atual }

& powershell -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "testar.ps1") -Filtro "QuadraRobo"
$falhou = $LASTEXITCODE -ne 0

$fotos = Join-Path $projeto "Saved\QuadraTeste\3440x1440"
if (-not $SoRobo) {
	Get-ChildItem $fotos -Filter "r-*.png" -ErrorAction SilentlyContinue | Remove-Item -Force
	Get-ChildItem $fotos -Filter "fpsrobo*" -ErrorAction SilentlyContinue | Remove-Item -Force
	$cenas = if ($SemFotos) { "fpsrobo" } else { "robo,fpsrobo" }
	& powershell -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "fotografar.ps1") -Cenas $cenas -Resolucoes "3440x1440"
}

New-Item -ItemType Directory -Force $destino | Out-Null
Copy-Item (Join-Path $atual "*") $destino -Force
if (-not $SoRobo) {
	Get-ChildItem $fotos -Filter "r-*.png" -ErrorAction SilentlyContinue | Copy-Item -Destination $destino -Force
	Get-ChildItem $fotos -Filter "fpsrobo*" -ErrorAction SilentlyContinue | Copy-Item -Destination $destino -Force
}
$argumentos = @((Join-Path $PSScriptRoot "resumo_robo.py"), "--ciclo", $Ciclo, "--origem", $atual)
if (-not $SoRobo) { $argumentos += @("--fps", (Join-Path $fotos "fpsrobo.txt")) }
& python @argumentos
Write-Host ""
Write-Host "Ciclo $Ciclo em $destino"
if ($falhou) { Write-Host "ATENCAO: algum cenario do robo falhou (erro no log); veja Saved\Logs\QuadraTestes.log"; exit 1 }
exit 0
