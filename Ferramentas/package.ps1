# Packages the standalone game into Build\Windows (Shipping), so it runs without the editor.
# Usage: powershell -ExecutionPolicy Bypass -File .\Ferramentas\package.ps1 [-Engine <path>] [-Jobs 4]
param(
	# Unreal 5.8 left the C: drive on 13/12/2026; this is the copy kept on the external SSD.
	[string]$Engine = "J:\Backup-PC\UE_5.8",
	[int]$Jobs = 4
)

$project = Split-Path $PSScriptRoot -Parent
$uat = Join-Path $Engine "Engine\Build\BatchFiles\RunUAT.bat"
if (-not (Test-Path $uat)) { throw "Unreal 5.8 not found at $Engine (plug in the external SSD or pass -Engine)." }
(Get-Process -Id $PID).PriorityClass = 'BelowNormal'
& $uat BuildCookRun "-project=$project\Quadra.uproject" -noP4 -platform=Win64 -clientconfig=Shipping `
	-build -cook -stage -pak -archive "-archivedirectory=$project\Build" -map=/Game/Quadra/Mapas/Cidade `
	"-ubtargs=-MaxParallelActions=$Jobs" -unattended -utf8output
$code = $LASTEXITCODE
# Read as loose files at run time and not staged by the cook: the game numbers (Data\) and the
# string table of the game data.
if ($code -eq 0) {
	$packaged = Join-Path $project "Build\Windows\Quadra"
	Copy-Item (Join-Path $project "Data") $packaged -Recurse -Force
	New-Item -ItemType Directory -Force (Join-Path $packaged "Content\Localization") | Out-Null
	Copy-Item (Join-Path $project "Content\Localization\QuadraDados.csv") (Join-Path $packaged "Content\Localization") -Force
}
exit $code
