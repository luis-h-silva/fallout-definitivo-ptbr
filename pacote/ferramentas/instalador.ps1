# Fallout: Versão Definitiva PT-BR - instalador e desinstalador
param([string]$Jogo = "", [switch]$Desinstalar, [switch]$SemPausa)

$ErrorActionPreference = "Stop"
$Raiz    = Split-Path -Parent $PSScriptRoot
$Origem  = Join-Path $Raiz "arquivos"
$Temp    = ""
$Host.UI.RawUI.WindowTitle = "Fallout: Versão Definitiva PT-BR"

function Titulo($t) { Write-Host ""; Write-Host "== $t" -ForegroundColor Yellow }
function Ok($t)     { Write-Host "   [ok] $t" -ForegroundColor Green }
function Info($t)   { Write-Host "   $t" -ForegroundColor Gray }
function Fim($codigo) {
    if ($Temp -and (Test-Path -LiteralPath $Temp)) { Remove-Item -LiteralPath $Temp -Recurse -Force -ErrorAction SilentlyContinue }
    if (-not $SemPausa) { Write-Host ""; Read-Host "Aperte ENTER para fechar" | Out-Null }
    exit $codigo
}
function Progresso($atividade, $i, $n, $detalhe) {
    $pct = [int](100 * $i / [Math]::Max($n, 1))
    Write-Progress -Activity $atividade -Status "$i de $n ($pct%)" -CurrentOperation $detalhe -PercentComplete $pct
    if ($i -eq $n -or $i % [Math]::Max([int]($n / 10), 1) -eq 0) {
        $cheio = [int]($pct / 5)
        Write-Host ("   [" + ("#" * $cheio) + ("." * (20 - $cheio)) + "] $pct%  ($i de $n)")
    }
}
# O Fallout 2 também tem MASTER.DAT e CRITTER.DAT.
function EhFallout($p) { return $p -and (Test-Path -LiteralPath (Join-Path $p "MASTER.DAT")) -and (Test-Path -LiteralPath (Join-Path $p "CRITTER.DAT")) -and -not (Test-Path -LiteralPath (Join-Path $p "fallout2.exe")) -and -not (Test-Path -LiteralPath (Join-Path $p "fallout2HR.exe")) }

function AcharJogo {
    $c = New-Object System.Collections.ArrayList
    $d = $Raiz
    while ($d) { [void]$c.Add($d); $d = Split-Path -Parent $d }

    $steam = @()
    foreach ($r in @("HKCU:\Software\Valve\Steam", "HKLM:\SOFTWARE\WOW6432Node\Valve\Steam", "HKLM:\SOFTWARE\Valve\Steam")) {
        $k = Get-ItemProperty -Path $r -ErrorAction SilentlyContinue
        if ($k) { foreach ($n in "SteamPath", "InstallPath") { if ($k.$n) { $steam += ($k.$n -replace "/", "\") } } }
    }
    foreach ($s in ($steam | Select-Object -Unique)) {
        [void]$c.Add((Join-Path $s "steamapps\common\Fallout"))
        $vdf = Join-Path $s "steamapps\libraryfolders.vdf"
        if (Test-Path -LiteralPath $vdf) {
            foreach ($m in [regex]::Matches([IO.File]::ReadAllText($vdf), '"path"\s+"([^"]+)"')) {
                [void]$c.Add((Join-Path ($m.Groups[1].Value -replace "\\\\", "\") "steamapps\common\Fallout"))
            }
        }
    }
    foreach ($p in "C:\GOG Games\Fallout", "C:\Program Files (x86)\GOG Galaxy\Games\Fallout") { [void]$c.Add($p) }
    foreach ($p in $c) { if (EhFallout $p) { return (Resolve-Path -LiteralPath $p).ProviderPath } }
    return ""
}

try {
    Write-Host ""
    Write-Host "  FALLOUT: VERSÃO DEFINITIVA PT-BR 1.0" -ForegroundColor Green
    Write-Host "  tela cheia nativa, correções de crash e textos em português do Brasil"

    Titulo "Procurando o jogo"
    if (-not $Jogo) { $Jogo = AcharJogo }
    if (-not $Jogo -and -not $SemPausa) { $Jogo = (Read-Host "   Não achei sozinho. Cole o caminho da pasta que tem o MASTER.DAT").Trim('"') }
    if (-not (EhFallout $Jogo)) { throw "Não encontrei o Fallout 1 (MASTER.DAT e CRITTER.DAT) em: '$Jogo'" }
    Ok $Jogo

    $rodando = Get-Process -ErrorAction SilentlyContinue | Where-Object {
        $_.Name -in "fallout-ptbr", "falloutw", "falloutwHR", "FalloutLauncher"
    }
    if ($rodando) { throw "O jogo está aberto. Feche o Fallout e rode de novo." }

    $Backup = Join-Path $Jogo "_backup-ptbr"
    $Lista  = Join-Path $Backup "instalados.txt"
    $Ansi   = [Text.Encoding]::GetEncoding(1252)
    $Utf8   = New-Object Text.UTF8Encoding($false)

    if ($Desinstalar) {
        Titulo "Removendo o mod"
        if (-not (Test-Path -LiteralPath $Lista)) { throw "Não há instalação do mod registrada nesta pasta." }
        $itens = @([IO.File]::ReadAllLines($Lista, $Utf8) | Where-Object { $_ })
        $n = 0
        foreach ($rel in $itens) {
            $alvo = Join-Path $Jogo $rel
            if (Test-Path -LiteralPath $alvo) { Remove-Item -LiteralPath $alvo -Force }
            $n++; Progresso "Apagando arquivos do mod" $n $itens.Count $rel
        }

        foreach ($rel in "fallout-ptbr.ini", "falha-ptbr.txt", "registro-ptbr.txt") {
            $alvo = Join-Path $Jogo $rel
            if (Test-Path -LiteralPath $alvo) { Remove-Item -LiteralPath $alvo -Force }
        }

        Titulo "Devolvendo os arquivos originais"
        $orig = Join-Path $Backup "originais"
        $volta = @(Get-ChildItem -LiteralPath $orig -Recurse -File -ErrorAction SilentlyContinue)
        $n = 0
        foreach ($f in $volta) {
            $rel = $f.FullName.Substring($orig.Length + 1)
            $dest = Join-Path $Jogo $rel
            [void][IO.Directory]::CreateDirectory((Split-Path -Parent $dest))
            Copy-Item -LiteralPath $f.FullName -Destination $dest -Force
            $n++; Progresso "Restaurando" $n $volta.Count $rel
        }

        # pastas que o mod criou e ficaram vazias
        $pastas = $itens | ForEach-Object { $p = Split-Path -Parent $_; while ($p) { $p; $p = Split-Path -Parent $p } } | Select-Object -Unique | Sort-Object Length -Descending
        foreach ($p in $pastas) {
            $d = Join-Path $Jogo $p
            if ((Test-Path -LiteralPath $d) -and -not (Get-ChildItem -LiteralPath $d -Force)) { Remove-Item -LiteralPath $d -Force }
        }
        Remove-Item -LiteralPath $Backup -Recurse -Force
        Write-Progress -Activity "Restaurando" -Completed
        Ok "Mod removido. Os seus jogos salvos (DATA\SAVEGAME) não foram tocados."
        Fim 0
    }

    Titulo "Conferindo o pacote"
    if (-not (Test-Path -LiteralPath $Origem)) {
        $zip = Join-Path $Raiz "arquivos.zip"
        if (-not (Test-Path -LiteralPath $zip)) { throw "Falta o arquivos.zip. Extraia o ZIP do mod inteiro antes de instalar." }
        Info "Extraindo arquivos.zip..."
        $Temp = Join-Path ([IO.Path]::GetTempPath()) ("fallout-ptbr-" + [Guid]::NewGuid().ToString("N"))
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        [IO.Compression.ZipFile]::ExtractToDirectory($zip, $Temp)
        $Origem = $Temp
        if (Test-Path -LiteralPath (Join-Path $Temp "arquivos")) { $Origem = Join-Path $Temp "arquivos" }
    }
    $arquivos = @(Get-ChildItem -LiteralPath $Origem -Recurse -File)
    if ($arquivos.Count -lt 700 -or -not (Test-Path -LiteralPath (Join-Path $Origem "fallout-ptbr.exe"))) { throw "O pacote está incompleto ($($arquivos.Count) arquivos). Extraia o ZIP inteiro antes de instalar." }
    Ok "$($arquivos.Count) arquivos"
    $tam = (Get-Item -LiteralPath (Join-Path $Jogo "MASTER.DAT")).Length
    if ($tam -ne 339379746) { Info "Aviso: seu MASTER.DAT não é o da versão Steam testada. Deve funcionar, mas não foi testado." }

    $jaInstalados = @{}
    if (Test-Path -LiteralPath $Lista) { foreach ($l in [IO.File]::ReadAllLines($Lista, $Utf8)) { $jaInstalados[$l] = $true } }

    # rel -> caminho de origem
    $plano = [ordered]@{}
    foreach ($a in $arquivos) { $plano[$a.FullName.Substring($Origem.Length + 1)] = $a.FullName }
    # O launcher da Steam não é alterado. O botão Jogar dele abre o falloutwHR.exe, que passa a ser o jogo com o mod.
    if (Test-Path -LiteralPath (Join-Path $Jogo "falloutwHR.exe")) { $plano["falloutwHR.exe"] = Join-Path $Origem "fallout-ptbr.exe" }

    # sobras da primeira versão do pacote
    foreach ($velho in "CONFIGURAR.bat", "ferramentas\configurar.ps1") {
        $v = Join-Path $Raiz $velho
        if (Test-Path -LiteralPath $v) { Remove-Item -LiteralPath $v -Force }
    }

    Titulo "Guardando os arquivos originais"
    $orig = Join-Path $Backup "originais"
    [void][IO.Directory]::CreateDirectory($orig)
    $guardar = @($plano.Keys) + "fallout.cfg"
    $g = 0
    foreach ($rel in $guardar) {
        $atual = Join-Path $Jogo $rel; $copia = Join-Path $orig $rel
        if ((Test-Path -LiteralPath $atual) -and -not (Test-Path -LiteralPath $copia) -and -not $jaInstalados[$rel]) {
            [void][IO.Directory]::CreateDirectory((Split-Path -Parent $copia))
            Copy-Item -LiteralPath $atual -Destination $copia; $g++
        }
    }
    Ok "$g arquivo(s) guardado(s) em _backup-ptbr"

    # Atualização: o que uma versão anterior instalou e esta não usa volta ao original.
    foreach ($rel in @($jaInstalados.Keys)) {
        if ($plano.Contains($rel) -or $rel -eq "fallout-ptbr.ini") { continue }
        $alvo = Join-Path $Jogo $rel; $copia = Join-Path $orig $rel
        if (Test-Path -LiteralPath $copia) { Copy-Item -LiteralPath $copia -Destination $alvo -Force; Remove-Item -LiteralPath $copia -Force; Info "devolvido: $rel" }
        elseif (Test-Path -LiteralPath $alvo) { Remove-Item -LiteralPath $alvo -Force }
        $jaInstalados.Remove($rel)
    }

    Titulo "Instalando"
    $todos = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($k in $jaInstalados.Keys) { [void]$todos.Add($k) }
    foreach ($k in $plano.Keys) { [void]$todos.Add($k) }
    [IO.File]::WriteAllLines($Lista, [string[]]@($todos), $Utf8)
    $n = 0
    foreach ($rel in $plano.Keys) {
        $dest = Join-Path $Jogo $rel
        $n++
        [void][IO.Directory]::CreateDirectory((Split-Path -Parent $dest))
        Copy-Item -LiteralPath $plano[$rel] -Destination $dest -Force
        Progresso "Copiando" $n $plano.Count $rel
    }

    Titulo "Ajustando o idioma"
    $cfg = Join-Path $Jogo "fallout.cfg"
    if (Test-Path -LiteralPath $cfg) { $t = [IO.File]::ReadAllText($cfg, $Ansi) }
    else { $t = "[preferences]`r`nsubtitles=0`r`nrunning=0`r`n`r`n[system]`r`ncritter_dat=critter.dat`r`ncritter_patches=data`r`nlanguage=english`r`nmaster_dat=master.dat`r`nmaster_patches=data`r`n`r`n[sound]`r`nmusic_path1=data\sound\music\`r`nmusic_path2=data\sound\music\`r`n" }
    foreach ($par in @(@("language", "portuguese", "system"), @("subtitles", "1", "preferences"), @("running", "1", "preferences"))) {
        $re = "(?m)^(" + $par[0] + ")=[^\r\n]*"
        if ($t -match $re) { $t = [regex]::Replace($t, $re, ($par[0] + "=" + $par[1])) }
        else { $t = $t -replace ("\[" + $par[2] + "\]"), ("[" + $par[2] + "]`r`n" + $par[0] + "=" + $par[1]) }
    }
    # O volume de fábrica (22281 de 32767) é baixo. Só mexe se ninguém mexeu ainda.
    foreach ($par in @(@("master_volume", "28000"), @("music_volume", "26000"), @("sndfx_volume", "26000"), @("speech_volume", "26000"))) {
        $t = [regex]::Replace($t, ("(?m)^(" + $par[0] + ")=22281(?=\r?$)"), ($par[0] + "=" + $par[1]))
    }
    # Cópias antigas do jogo podem ter arquivos marcados como somente leitura.
    if (Test-Path -LiteralPath $cfg) { (Get-Item -LiteralPath $cfg -Force).IsReadOnly = $false }
    [IO.File]::WriteAllText($cfg, $t, $Ansi)
    Ok "português do Brasil, legendas ligadas, correr sempre, volume um pouco mais alto"

    Titulo "Conferindo a cópia"
    $ruins = 0; $n = 0
    foreach ($rel in $plano.Keys) {
        $n++
        if ((Get-FileHash -LiteralPath $plano[$rel]).Hash -ne (Get-FileHash -LiteralPath (Join-Path $Jogo $rel)).Hash) { $ruins++; Info "diferente: $rel" }
        Progresso "Conferindo" $n $plano.Count $rel
    }
    Write-Progress -Activity "Conferindo" -Completed
    if ($ruins) { throw "$ruins arquivo(s) não foram copiados direito. Rode o instalador de novo." }
    Ok "tudo certo"

    Write-Host ""
    Write-Host "  PRONTO! Abra pela Steam e clique em Jogar, ou use o fallout-ptbr.exe para pular o launcher." -ForegroundColor Green
    Write-Host "  Ajustes do mod:          dentro do jogo, em OPÇÕES"
    Write-Host "  Para voltar ao original: DESINSTALAR.bat"
    Fim 0
}
catch {
    Write-Host ""
    Write-Host "  ERRO: $($_.Exception.Message)" -ForegroundColor Red
    Fim 1
}
