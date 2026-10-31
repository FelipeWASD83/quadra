# Roda os testes de automação do Quadra sem abrir janela nem placa de vídeo
# (-nullrhi) e resume o relatório. Sai com 1 se algum teste falhou ou se
# nenhum teste rodou.
# Uso: powershell -ExecutionPolicy Bypass -File .\Ferramentas\testar.ps1 [-Filtro Quadra.Sim]
# O padrao "Quadra." deixa de fora a sonda (QuadraDiag) e o jogador-robo (QuadraRobo, uns 5 minutos).
param(
	[string]$Filtro = "Quadra.",
	[string]$Engine = "C:\Program Files\Epic Games\UE_5.8"
)

[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$projeto = Split-Path $PSScriptRoot -Parent
$uproject = Join-Path $projeto "Quadra.uproject"
$editor = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$relatorio = Join-Path $projeto "Saved\Testes\relatorio"
if (Test-Path $relatorio) { Remove-Item -Recurse -Force $relatorio }
New-Item -ItemType Directory -Force $relatorio | Out-Null

$argumentos = @(
	"`"$uproject`"",
	"-ExecCmds=`"Automation RunTests $Filtro`"",
	"-TestExit=`"Automation Test Queue Empty`"",
	"-ReportExportPath=`"$relatorio`"",
	"-unattended", "-nullrhi", "-nosplash", "-nosound", "-nopause",
	"-log=QuadraTestes.log"
)
Write-Host "Rodando os testes '$Filtro'..."
$proc = Start-Process $editor -ArgumentList $argumentos -PassThru -Wait -WindowStyle Hidden

$indice = Join-Path $relatorio "index.json"
if (-not (Test-Path $indice)) {
	Write-Host "Sem relatorio (o editor saiu com $($proc.ExitCode)). Log: Saved\Logs\QuadraTestes.log"
	exit 1
}
$dados = Get-Content $indice -Raw -Encoding UTF8 | ConvertFrom-Json
foreach ($teste in $dados.tests) {
	$marca = if ($teste.state -eq "Success") { "ok   " } else { "FALHA" }
	Write-Host "$marca $($teste.fullTestPath)"
	if ($teste.state -ne "Success") {
		foreach ($entrada in $teste.entries) {
			if ($entrada.event.type -eq "Error") { Write-Host "        $($entrada.event.message)" }
		}
	}
}
Write-Host ""
Write-Host "Passaram: $($dados.succeeded)  Falharam: $($dados.failed)  Com aviso: $($dados.succeededWithWarnings)"
if ($dados.failed -gt 0 -or ($dados.succeeded + $dados.succeededWithWarnings) -eq 0) { exit 1 }
exit 0
