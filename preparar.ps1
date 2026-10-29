# Deixa o Quadra pronto para abrir: compila o C++ e gera os materiais e o mapa.
# Rodar depois de clonar e depois de mexer no C++.
# Uso: powershell -ExecutionPolicy Bypass -File .\preparar.ps1
param(
	[string]$Engine = "C:\Program Files\Epic Games\UE_5.8"
)

$ErrorActionPreference = "Stop"
$projeto = $PSScriptRoot
$uproject = Join-Path $projeto "Quadra.uproject"

if (-not (Test-Path (Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor.exe"))) {
	Write-Error "Unreal 5.8 nao encontrada em $Engine (passe -Engine <pasta>)."
}

& (Join-Path $projeto "Ferramentas\compilar.ps1") -Engine $Engine
if ($LASTEXITCODE -ne 0) { Write-Error "A compilacao nao passou (codigo $LASTEXITCODE)." }

Write-Host "Gerando materiais e mapa..."
$script = Join-Path $projeto "Ferramentas\criar_conteudo.py"
$cmd = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
& $cmd $uproject -run=pythonscript "-script=$script" -unattended -nosplash -nopause -nullrhi -stdout -FullStdOutLogOutput | Select-String "QUADRA:|Error" | ForEach-Object { $_.Line }
if ($LASTEXITCODE -ne 0) { Write-Error "Script de conteudo falhou (codigo $LASTEXITCODE)." }

Write-Host "Pronto. Para jogar: jogar.bat. Para abrir no editor: Quadra.uproject."
