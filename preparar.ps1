# Deixa o Quadra pronto para abrir: compila o C++, gera materiais, mapa, sons e icones e compila os idiomas.
# Rodar depois de clonar e depois de mexer no C++.
# Uso: powershell -ExecutionPolicy Bypass -File .\preparar.ps1
param(
	[string]$Engine = "C:\Program Files\Epic Games\UE_5.8"
)

$projeto = $PSScriptRoot
$uproject = Join-Path $projeto "Quadra.uproject"

if (-not (Test-Path (Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor.exe"))) {
	Write-Host "Unreal 5.8 nao encontrada em $Engine (passe -Engine <pasta>)." -ForegroundColor Red
	exit 1
}

# Com o editor ou o jogo do Quadra aberto, a DLL fica presa e a compilacao falha.
$aberto = Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%'" | Where-Object { $_.CommandLine -match "Quadra\.uproject" }
if ($aberto) {
	Write-Host "Feche o editor ou o jogo do Quadra antes (processo $($aberto[0].ProcessId) aberto)." -ForegroundColor Red
	exit 1
}

& (Join-Path $projeto "Ferramentas\compilar.ps1") -Engine $Engine
if ($LASTEXITCODE -ne 0) {
	Write-Host "A compilacao nao passou (codigo $LASTEXITCODE); o motivo esta logo acima." -ForegroundColor Red
	exit 1
}

Write-Host "Gerando materiais e mapa..."
$script = Join-Path $projeto "Ferramentas\criar_conteudo.py"
$cmd = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
# A Unreal escreve no log coisas como "Failed to load 'aqProf.dll'" (procura de
# profiler que nao esta instalado, inofensivo). So interessa o que e do Quadra,
# erro do Python e o resumo final.
$saida = & $cmd $uproject -run=pythonscript "-script=$script" -unattended -nosplash -nopause -nullrhi -stdout -FullStdOutLogOutput 2>&1 | ForEach-Object { "$_" }
$codigo = $LASTEXITCODE
$saida | Select-String -CaseSensitive -Pattern "QUADRA:|LogPython: Error|Traceback|Error: |Success - |Failure - " | ForEach-Object { $_.Line -replace "^\[[^\]]*\]\[[^\]]*\]", "" }
if ($codigo -ne 0 -or ($saida | Select-String -CaseSensitive -Pattern "LogPython: Error|Failure - ")) {
	Write-Host "A geracao de materiais e mapa falhou (codigo $codigo); veja as linhas acima." -ForegroundColor Red
	exit 1
}

Write-Host "Desenhando os icones..."
python (Join-Path $projeto "Ferramentas\desenhar_icones_jogo.py")
if ($LASTEXITCODE -ne 0) {
	Write-Host "Os icones nao sairam (precisa do Pillow: python -m pip install pillow)." -ForegroundColor Red
	exit 1
}

Write-Host "Compilando os idiomas..."
& (Join-Path $projeto "Ferramentas\localizar.ps1") -Engine $Engine
if ($LASTEXITCODE -ne 0) {
	Write-Host "A localizacao falhou; veja as linhas acima." -ForegroundColor Red
	exit 1
}

Write-Host "Gerando a arte do menu (o jogo tira a foto escondido, uns 2 minutos)..."
& (Join-Path $projeto "Ferramentas\gerar_arte_menu.ps1") -Engine $Engine
if ($LASTEXITCODE -ne 0) {
	# Sem a arte o jogo abre igual, com o fundo do menu liso.
	Write-Host "A arte do menu nao saiu (precisa de placa com ray tracing); o menu fica com o fundo liso." -ForegroundColor Yellow
}

Write-Host "Pronto. Para jogar: jogar.bat. Para abrir no editor: Quadra.uproject." -ForegroundColor Green
