# Abre o jogo escondido (-RenderOffscreen), roda cenas de teste e guarda as
# fotos e o fps.txt em Saved\QuadraTeste\<resolucao>\. Nunca abre janela.
# Uso: powershell -ExecutionPolicy Bypass -File .\Ferramentas\fotografar.ps1 [-Cenas hud,camera,fps] [-Resolucoes 3440x1440,1080x1920] [-Comandos "r.X 0,r.Y 1"]
#   -Comandos  comandos de console rodados ao abrir (para testar uma hipotese sem recompilar)
#   -PerfilGPU na cena fps, grava um ProfileGPU no log no meio da medicao
#   -Sem pedestres,chuva,noite na cena fps, mede sem eles (para ver quanto cada um custa)
#   -Velocidade na cena fps, mede em outra velocidade (padrao 4x; ex.: 50x)
#   -Luzes     na cena robo, so estas (dia,noite,chuva,crime,fogo,doenca), para afinar o visual depressa
#   -SemHud    foto sem a interface (fundo de arte e de estudo de tela)
#   -Telas     na cena interface, so estas (hud-clara,menu-principal,...); -Tamanho 2.0 aumenta a interface; -SemNavegar so fotografa
#   -Placa     auto (padrao), integrada ou nvidia. Pedido dele (30/10/2026): cena so de imagem roda no video
#              integrado do processador; a placa NVIDIA so mede fps (cena fps) e so se estiver livre. A cena
#              ultra (path tracing) precisa de ray tracing e tambem vai na 3060.
#   -FpsIntegrada teto de quadros por segundo na GPU integrada (padrao 8). Pedido dele: no maximo 50% do
#              video integrado. O script mede o uso da GPU pelo jogo durante a cena e avisa se passar.
param(
	[string[]]$Cenas = @("hud", "camera", "fps"),
	[string[]]$Resolucoes = @("3440x1440"),
	[string]$Engine = "J:\Backup-PC\UE_5.8",
	[string]$Comandos = "",
	[switch]$PerfilGPU,
	[string]$Velocidade = "",
	[string]$Sem = "",
	[string]$Luzes = "",
	[switch]$SemHud,
	[string]$Telas = "",
	[string]$Tamanho = "",
	[switch]$SemNavegar,
	[ValidateSet("auto", "integrada", "nvidia")]
	[string]$Placa = "auto",
	[int]$FpsIntegrada = 8,
	[int]$LimiteUso = 50,
	# Quanto a placa NVIDIA pode estar ocupada antes da cena. Um video no navegador passa de 15: subir da um piso do fps.
	[int]$OcupadaAte = 15
)

# Uso do motor 3D da placa pelo processo, em %: soma dos motores 3D de cada placa e fica com a maior.
function UsoDaGpu([int]$ProcessoId) {
	$motores = Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -ErrorAction SilentlyContinue |
		Where-Object { $_.Name -match "^pid_$($ProcessoId)_luid_(\w+_\w+)_phys_\d+_eng_\d+_engtype_3D$" }
	$porPlaca = @{}
	foreach ($m in $motores) {
		$null = $m.Name -match "luid_(\w+_\w+)_phys"
		$porPlaca[$Matches[1]] = [int]$porPlaca[$Matches[1]] + [int]$m.UtilizationPercentage
	}
	if ($porPlaca.Count -eq 0) { return 0 }
	return ($porPlaca.Values | Measure-Object -Maximum).Maximum
}

# Indice da GPU integrada na lista da Unreal (o log de uma partida anterior diz; sem log, 1, como neste PC).
function IndiceIntegrada {
	$logs = Get-ChildItem (Join-Path (Split-Path $PSScriptRoot -Parent) "Saved\Logs") -Filter "*.log" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending
	foreach ($l in $logs) {
		$m = Select-String -Path $l.FullName -Pattern "Found D3D12 adapter (\d+): Intel" -List
		if ($m) { return [int]$m.Matches[0].Groups[1].Value }
	}
	return 1
}

# A placa NVIDIA esta livre? Media de cinco leituras do nvidia-smi; acima de 15% alguem esta usando (jogo, render). Era 35%
# ate o ciclo 6 do ciclo de melhoria, e um jogo leve aberto (37%) passava e estragava a medicao.
function NvidiaLivre {
	$soma = 0
	for ($i = 0; $i -lt 5; $i++) {
		$uso = & nvidia-smi --query-gpu=utilization.gpu --format=csv,noheader,nounits 2>$null
		$soma += [int]("$uso".Trim())
		Start-Sleep -Milliseconds 400
	}
	return ($soma / 5) -le $OcupadaAte
}

$integrada = IndiceIntegrada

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
		$naNvidia = $Placa -eq "nvidia" -or ($Placa -eq "auto" -and ($cena -eq "fps" -or $cena -eq "fpsrobo" -or $cena -eq "ultra"))
		if ($naNvidia -and -not (NvidiaLivre)) {
			Write-Host "== $cena ($resolucao): pulada, a placa NVIDIA esta ocupada (ela so entra livre)"
			$falhou = $true
			continue
		}
		$argumentos = @("`"$uproject`"", "-game", "-RenderOffscreen", "-windowed", "-ForceRes", "-ResX=$largura", "-ResY=$altura",
			"-QuadraTeste=$cena", "-unattended", "-nosplash", "-nosound", "-log=$log")
		$cmds = $Comandos
		# Na integrada: teto de quadros, qualidade baixa e metade da resolução de render (a foto sai no tamanho certo),
		# e o pool de texturas pequeno, porque a memória de vídeo dela é a RAM do sistema.
		if (-not $naNvidia) {
			$argumentos += @("-QuadraMaxFps=$FpsIntegrada", "-QuadraLeve")
			$cmds = (@("r.Streaming.PoolSize 512") + @($cmds | Where-Object { $_ })) -join ","
		}
		if ($cmds) { $argumentos += "-ExecCmds=`"$cmds`"" }
		if ($PerfilGPU) { $argumentos += "-QuadraPerfilGPU" }
		if ($Velocidade) { $argumentos += "-QuadraVelocidade=$Velocidade" }
		if ($Sem) { $argumentos += "-QuadraFpsSem=$Sem" }
		if ($SemHud) { $argumentos += "-NoHud" }
		if ($Telas) { $argumentos += "-QuadraTelas=$Telas" }
		if ($Tamanho) { $argumentos += "-QuadraInterface=$Tamanho" }
		if ($SemNavegar) { $argumentos += "-QuadraSemNavegar" }
		if ($Luzes) { $argumentos += "-QuadraLuzes=$Luzes" }
		if (-not $naNvidia) { $argumentos += "-graphicsadapter=$integrada" }
		$proc = Start-Process $editor -ArgumentList $argumentos -PassThru
		# Mede o uso da GPU pelo jogo a cada segundo, sem contar os primeiros 15 s (abrir o mapa e compilar).
		$amostras = New-Object System.Collections.Generic.List[int]
		$picoRam = 0
		$inicio = Get-Date
		while (-not $proc.HasExited) {
			Start-Sleep -Seconds 1
			if (((Get-Date) - $inicio).TotalSeconds -gt 15 -and -not $proc.HasExited) { $amostras.Add((UsoDaGpu $proc.Id)) }
			try { $proc.Refresh(); $picoRam = [math]::Max($picoRam, $proc.WorkingSet64) } catch {}
		}
		$proc.WaitForExit()
		Write-Host "== $cena ($resolucao): saiu com $($proc.ExitCode) ($(if ($naNvidia) { 'placa NVIDIA' } else { "GPU integrada, adaptador $integrada, teto de $FpsIntegrada fps" }))"
		if ($amostras.Count -gt 0) {
			$media = [math]::Round(($amostras | Measure-Object -Average).Average)
			$pico = ($amostras | Measure-Object -Maximum).Maximum
			Write-Host "   uso da GPU pelo jogo: media $media%, pico $pico% ($($amostras.Count) leituras); RAM do jogo no pico: $([math]::Round($picoRam / 1GB, 1)) GB"
			if (-not $naNvidia -and $media -gt $LimiteUso) { Write-Host "   ACIMA do limite de $LimiteUso% na integrada: baixe o -FpsIntegrada" -ForegroundColor Yellow }
		}
		$linhas = Select-String -Path (Join-Path $projeto "Saved\Logs\$log") -Pattern "QUADRA:|Fatal error|Ensure condition|LogCity: Error|LogCity: Warning"
		$linhas | ForEach-Object { "   " + ($_.Line -replace "^\[[^\]]*\]\[[^\]]*\]", "") }
		if ($proc.ExitCode -ne 0 -or ($linhas | Where-Object { $_.Line -match "FALHA|Fatal error|Ensure condition|LogCity: Error" })) { $falhou = $true }
		Get-ChildItem $saida -File | Move-Item -Destination $destino -Force
	}
}
if ($falhou) { exit 1 }
