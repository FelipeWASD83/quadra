# Abre o jogo escondido (-RenderOffscreen), roda cenas de teste e guarda as
# fotos e o fps.txt em Saved\QuadraTeste\<resolucao>\. Nunca abre janela.
# Uso: powershell -ExecutionPolicy Bypass -File .\Ferramentas\fotografar.ps1 [-Cenas hud,camera,fps] [-Resolucoes 3440x1440,1080x1920] [-Comandos "r.X 0,r.Y 1"]
#   -Comandos  comandos de console rodados ao abrir (para testar uma hipotese sem recompilar)
#   -PerfilGPU na cena fps, grava um ProfileGPU no log no meio da medicao
#   -Sem pedestres,chuva,noite na cena fps, mede sem eles (para ver quanto cada um custa)
#   -Velocidade na cena fps, mede em outra velocidade (padrao 4x; ex.: 50x)
param(
	[string[]]$Cenas = @("hud", "camera", "fps"),
	[string[]]$Resolucoes = @("3440x1440"),
	[string]$Engine = "C:\Program Files\Epic Games\UE_5.8",
	[string]$Comandos = "",
	[switch]$PerfilGPU,
	[string]$Velocidade = "",
	[string]$Sem = ""
)

$Cenas = $Cenas | ForEach-Object { $_ -split "," } | Where-Object { $_ }
$Resolucoes = $Resolucoes | ForEach-Object { $_ -split "," } | Where-Object { $_ }
$projeto = Split-Path $PSScriptRoot -Parent
$uproject = Join-Path $projeto "Quadra.uproject"
$editor = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor.exe"
$saida = Join-Path $projeto "Saved\QuadraTeste"

$falhou = $false
foreach ($resolucao in $Resolucoes) {
	$largura, $altura = $resolucao.Split("x")
	$destino = Join-Path $saida $resolucao
	New-Item -ItemType Directory -Force $destino | Out-Null
	foreach ($cena in $Cenas) {
		$log = "foto-$cena-$resolucao.log"
		$argumentos = @("`"$uproject`"", "-game", "-RenderOffscreen", "-windowed", "-ForceRes", "-ResX=$largura", "-ResY=$altura",
			"-QuadraTeste=$cena", "-unattended", "-nosplash", "-nosound", "-log=$log")
		if ($Comandos) { $argumentos += "-ExecCmds=`"$Comandos`"" }
		if ($PerfilGPU) { $argumentos += "-QuadraPerfilGPU" }
		if ($Velocidade) { $argumentos += "-QuadraVelocidade=$Velocidade" }
		if ($Sem) { $argumentos += "-QuadraFpsSem=$Sem" }
		$proc = Start-Process $editor -ArgumentList $argumentos -PassThru -Wait
		Write-Host "== $cena ($resolucao): saiu com $($proc.ExitCode)"
		$linhas = Select-String -Path (Join-Path $projeto "Saved\Logs\$log") -Pattern "QUADRA:|Fatal error|Ensure condition|LogCity: Error|LogCity: Warning"
		$linhas | ForEach-Object { "   " + ($_.Line -replace "^\[[^\]]*\]\[[^\]]*\]", "") }
		if ($proc.ExitCode -ne 0 -or ($linhas | Where-Object { $_.Line -match "FALHA|Fatal error|Ensure condition|LogCity: Error" })) { $falhou = $true }
		Get-ChildItem $saida -File | Move-Item -Destination $destino -Force
	}
}
if ($falhou) { exit 1 }
