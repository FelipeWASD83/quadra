# Coleta os textos do Quadra, junta as traduções dos .po e compila os .locres.
# Os .po de Localizacao\ são a fonte das traduções (no git); o Content\ é gerado.
# Depois de rodar, os .po de Localizacao\ ganham as chaves novas (com tradução
# vazia): preencher e rodar de novo. O conferir_traducoes.py diz o que falta.
# Uso: powershell -ExecutionPolicy Bypass -File .\Ferramentas\localizar.ps1
param(
	[string]$Engine = "C:\Program Files\Epic Games\UE_5.8"
)

$projeto = Split-Path $PSScriptRoot -Parent
$uproject = Join-Path $projeto "Quadra.uproject"
$cmd = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$conteudo = Join-Path $projeto "Content\Localization\Game"
$fontes = Join-Path $projeto "Localizacao"

# A tabela dos JSON precisa existir antes da coleta (ela entra pela macro do Quadra.cpp).
python (Join-Path $PSScriptRoot "textos_dos_dados.py")
if ($LASTEXITCODE -ne 0) {
	Write-Host "textos_dos_dados.py falhou" -ForegroundColor Red
	exit 1
}

# Os .po versionados entram no lugar onde a Unreal procura.
if (Test-Path $fontes) {
	Get-ChildItem $fontes -Filter *.po | ForEach-Object {
		$cultura = $_.BaseName
		$pasta = Join-Path $conteudo $cultura
		New-Item -ItemType Directory -Force $pasta | Out-Null
		Copy-Item $_.FullName (Join-Path $pasta "Game.po") -Force
	}
}

$log = Join-Path $projeto "Saved\Logs\localizar.log"
& $cmd $uproject -run=GatherText -config="Config/Localization/Game.ini" -unattended -nosplash -nopause -nullrhi -stdout -abslog="$log" 2>&1 | Out-Null
$codigo = $LASTEXITCODE
$avisos = Select-String -Path $log -Pattern "LogGatherText.*(Error|Warning)|Error: " | Where-Object { $_.Line -notmatch "aqProf|VtuneApi" }
if ($avisos) {
	$avisos | Select-Object -First 30 | ForEach-Object { Write-Host $_.Line }
}
if ($codigo -ne 0) {
	Write-Host "A coleta falhou (codigo $codigo); log em $log" -ForegroundColor Red
	exit 1
}

# De volta para o git: os .po exportados (com as chaves novas).
New-Item -ItemType Directory -Force $fontes | Out-Null
Get-ChildItem $conteudo -Directory | ForEach-Object {
	$po = Join-Path $_.FullName "Game.po"
	if (Test-Path $po) {
		Copy-Item $po (Join-Path $fontes ($_.Name + ".po")) -Force
	}
}
# A exportação da Unreal reescreve o cabeçalho: a marca de "não revisado" volta a cada rodada.
$marca = "# NAO REVISADO POR NATIVO: traducao feita por IA (Claude) a partir do pt-BR; pode ter erro de tom."
Get-ChildItem $fontes -Filter *.po | Where-Object { $_.BaseName -ne "pt-BR" } | ForEach-Object {
	$texto = [System.IO.File]::ReadAllText($_.FullName, [System.Text.Encoding]::UTF8)
	if (-not $texto.Contains($marca)) {
		[System.IO.File]::WriteAllText($_.FullName, $marca + "`n" + $texto, (New-Object System.Text.UTF8Encoding $true))
	}
}

python (Join-Path $PSScriptRoot "conferir_traducoes.py")
if ($LASTEXITCODE -ne 0) {
	Write-Host "Ha traducao faltando ou quebrada (lista acima): preencha os .po de Localizacao\ e rode de novo." -ForegroundColor Yellow
}

$locres = (Get-ChildItem $conteudo -Recurse -Filter Game.locres).Count
Write-Host "Localizacao pronta: $locres idioma(s) compilado(s). Log: $log" -ForegroundColor Green
