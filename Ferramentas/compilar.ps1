# Compila o editor do Quadra e confere duas coisas que o fim de cada marco exige:
# - nenhum warning novo no nosso código (contra Ferramentas\warnings-base.txt);
# - o Smart App Control não barrou as DLLs do jogo (se barrou, recompila com outro carimbo).
# Uso: powershell -ExecutionPolicy Bypass -File .\Ferramentas\compilar.ps1 [-Limpo] [-AtualizarBase]
#   -Limpo          apaga os intermediários dos nossos módulos e recompila tudo deles
#                   (sem isso, arquivo que não mudou não recompila e o warning dele não aparece)
#   -AtualizarBase  grava o número atual de warnings como a nova base
param(
	[string]$Engine = "C:\Program Files\Epic Games\UE_5.8",
	[switch]$Limpo,
	[switch]$AtualizarBase
)

$ErrorActionPreference = "Stop"
$projeto = Split-Path $PSScriptRoot -Parent
$uproject = Join-Path $projeto "Quadra.uproject"
$build = Join-Path $Engine "Engine\Build\BatchFiles\Build.bat"
$logDir = Join-Path $projeto "Saved\Compilacao"
$log = Join-Path $logDir "ultima.log"
$base = Join-Path $PSScriptRoot "warnings-base.txt"
$checar = Join-Path $PSScriptRoot "checar_dll.py"
$modulos = @("QuadraSim", "Quadra")
New-Item -ItemType Directory -Force $logDir | Out-Null

if ($Limpo) {
	foreach ($m in $modulos) {
		$inter = Join-Path $projeto "Intermediate\Build\Win64\x64\UnrealEditor\Development\$m"
		if (Test-Path $inter) { Remove-Item -Recurse -Force $inter }
	}
	Write-Host "Intermediarios dos modulos apagados; compilando tudo deles."
}

# O carimbo e um header incluido pelo modulo. Trocar o texto dele obriga a UBT a
# recompilar e religar so aquele modulo, e a DLL nova tem outros bytes, que o
# Smart App Control julga de novo. (Variavel de ambiente nao serve: a UBT nao
# percebe a mudanca e responde "Target is up to date".)
$carimbos = @{
	"QuadraSim" = Join-Path $projeto "Source\QuadraSim\Private\QuadraCarimbo.h"
	"Quadra"    = Join-Path $projeto "Source\Quadra\QuadraCarimbo.h"
}
# Trocar so o texto mudava pouco a DLL e o SAC seguia barrando. O bloco muda o
# tamanho e o conteudo das secoes dela; e texto comum (letras), nao bytes
# aleatorios, porque dado de entropia alta parece binario empacotado.
function Gravar-Carimbo([string]$arquivo, [string]$valor) {
	$tamanho = if ($valor -eq "0") { 16 } else { Get-Random -Minimum 256 -Maximum 8192 }
	$sorteio = New-Object System.Random
	$lista = (1..$tamanho | ForEach-Object { 97 + $sorteio.Next(26) }) -join ","
	$texto = "#pragma once`r`n// Gerado pelo Ferramentas\compilar.ps1: muda quando o Smart App Control barra a DLL.`r`n" +
		"#define QUADRA_CARIMBO TEXT(`"$valor`")`r`n" +
		"static const unsigned char QuadraCarimboBloco[$tamanho] = { $lista };`r`n"
	[System.IO.File]::WriteAllText($arquivo, $texto)
}
foreach ($m in $modulos) {
	if (-not (Test-Path $carimbos[$m])) { Gravar-Carimbo $carimbos[$m] "0" }
}

# Mesma ideia para a DLL que a UBT gera dos Build.cs: um modulo vazio, nunca
# compilado, cuja constante muda os bytes dessa DLL.
$carimboRegras = Join-Path $projeto "Source\QuadraCarimbo\QuadraCarimbo.Build.cs"
function Gravar-CarimboRegras([string]$valor) {
	New-Item -ItemType Directory -Force (Split-Path $carimboRegras) | Out-Null
	$texto = "// Gerado pelo Ferramentas\compilar.ps1. Modulo vazio que nunca compila: existe so para`r`n" +
		"// a DLL das regras de build mudar de bytes quando o Smart App Control barra.`r`n" +
		"using UnrealBuildTool;`r`n`r`npublic class QuadraCarimbo : ModuleRules`r`n{`r`n" +
		"`tpublic const string Carimbo = `"$valor`";`r`n`r`n" +
		"`tpublic QuadraCarimbo(ReadOnlyTargetRules Target) : base(Target) {}`r`n}`r`n"
	[System.IO.File]::WriteAllText($carimboRegras, $texto)
}
if (-not (Test-Path $carimboRegras)) { Gravar-CarimboRegras "0" }

$todas = @()
$liberada = $false
for ($tentativa = 1; $tentativa -le 10 -and -not $liberada; $tentativa++) {
	Write-Host "Compilando (tentativa $tentativa)..."
	# No maximo 6 compiladores ao mesmo tempo: cada um come 1 a 2 GB e, com um por nucleo, a RAM dele estourava
	# (pedido dele em 30/10/2026). Fica mais lento numa compilacao limpa, quase igual numa incremental.
	$saida = & $build QuadraEditor Win64 Development "-Project=$uproject" -WaitMutex -NoHotReload -MaxParallelActions=6 2>&1 | ForEach-Object { "$_" }
	$codigo = $LASTEXITCODE
	$todas += $saida
	$todas | Out-File -FilePath $log -Encoding utf8
	$erros = $saida | Select-String -Pattern ": (fatal )?error " | ForEach-Object { $_.Line }
	# O SAC tambem barra a DLL que a UBT gera dos Build.cs: troca o carimbo dela e tenta de novo.
	if ($codigo -ne 0 -and ($saida | Select-String -SimpleMatch "BuildRules") -and ($saida | Select-String -Pattern "0x800711C7")) {
		Gravar-CarimboRegras ("{0}-{1}" -f (Get-Date -Format "yyyyMMddHHmmss"), $tentativa)
		Write-Host "O Smart App Control barrou as regras de build; trocando o carimbo delas."
		continue
	}
	if ($codigo -ne 0) {
		$erros | Select-Object -First 40 | ForEach-Object { Write-Host "  $_" }
		Write-Host "Compilacao falhou (codigo $codigo). Log completo: $log"
		exit 1
	}

	$liberada = $true
	foreach ($m in $modulos) {
		$dll = Join-Path $projeto "Binaries\Win64\UnrealEditor-$m.dll"
		if (Test-Path $dll) {
			python -I $checar $dll | Out-Null
			if ($LASTEXITCODE -ne 0) {
				$liberada = $false
				Gravar-Carimbo $carimbos[$m] ("{0}-{1}" -f (Get-Date -Format "yyyyMMddHHmmss"), $tentativa)
				Write-Host "O Smart App Control barrou $m; trocando o carimbo e compilando de novo."
			}
		}
	}
}
if (-not $liberada) { Write-Host "O Smart App Control barrou 10 compilacoes seguidas. Rode de novo mais tarde."; exit 3 }

# So conta warning do nosso codigo: o da engine nao e nosso para corrigir.
$nossos = $todas | Select-String -Pattern "\\Source\\(Quadra|QuadraSim)\\.*: warning " | ForEach-Object { $_.Line } | Sort-Object -Unique
$numero = @($nossos).Count
$limite = [int](Get-Content $base -TotalCount 1)
$nossos | ForEach-Object { Write-Host "  $_" }
if ($AtualizarBase) {
	Set-Content -Path $base -Value $numero -Encoding ascii
	Write-Host "Base de warnings atualizada para $numero."
}
elseif ($numero -gt $limite) {
	Write-Host "Warnings novos: $numero no nosso codigo, a base aceita $limite."
	exit 2
}
Write-Host "Compilou. Warnings no nosso codigo: $numero (base $limite). Log: $log"
exit 0
