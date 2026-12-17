# DiscordDirect installer
# Usage: irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/install.ps1 | iex
param(
    [switch]$SelfElevated,
    [switch]$Russia
)

$ErrorActionPreference = 'Stop'
$Repo = 'enswrdev/discorDirect'
$ScriptUrl = "https://raw.githubusercontent.com/$Repo/main/install.ps1"
$ApiUrl = "https://api.github.com/repos/$Repo/releases/latest"
$ServiceName = 'DiscordDirect'
$InstallDir = Join-Path $env:ProgramFiles 'DiscordDirect'
$RequiredFiles = @('DiscordDirect.exe', 'WinDivert.dll', 'WinDivert64.sys', 'discord-hosts.txt', 'LICENSE', 'VERSION.txt', 'bin/discordirect.cmd')

function Test-IsAdmin {
    $id = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($id)
    return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

function Add-InstallDirToMachinePath {
    param([string]$Dir)
    $entry = $Dir.TrimEnd('\')
    $machinePath = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    if ($null -eq $machinePath) { $machinePath = '' }
    $machinePath = $machinePath.TrimEnd(';')
    $found = $false
    foreach ($part in ($machinePath -split ';')) {
        $candidate = $part.Trim().Trim('"').TrimEnd('\')
        if ($candidate -ieq $entry) { $found = $true; break }
    }
    if (-not $found) {
        $newPath = if ($machinePath.Length -gt 0) { "$machinePath;$entry" } else { $entry }
        [Environment]::SetEnvironmentVariable('Path', $newPath, 'Machine')
        Write-Host 'DiscordDirect klasoru sistem PATH ortamina eklendi.'
    }
    # Tell Explorer and new shells that the environment changed (best effort).
    try {
        $sig = '[DllImport("user32.dll", SetLastError=true, CharSet=CharSet.Auto)] public static extern IntPtr SendMessageTimeout(IntPtr hWnd, uint Msg, UIntPtr wParam, string lParam, uint fuFlags, uint uTimeout, out UIntPtr lpdwResult);'
        if (-not ('DiscordDirect.NativeMethods' -as [type])) {
            Add-Type -Namespace DiscordDirect -Name NativeMethods -MemberDefinition $sig -ErrorAction Stop
        }
        $result = [UIntPtr]::Zero
        [DiscordDirect.NativeMethods]::SendMessageTimeout([IntPtr]0xffff, 0x001A, [UIntPtr]::Zero, 'Environment', 2, 5000, [ref]$result) | Out-Null
    }
    catch { }
}

# Only the installation needs administrator rights. Self-elevate once via UAC.
if (-not (Test-IsAdmin)) {
    Write-Host 'DiscordDirect kurulumu yonetici yetkisi gerektirir. UAC izni isteniyor...' -ForegroundColor Yellow
    $tmpScript = Join-Path ([IO.Path]::GetTempPath()) ("DiscordDirect-install-" + [Guid]::NewGuid().ToString('N') + '.ps1')
    try {
        try {
            [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
            $scriptText = (Invoke-WebRequest -Uri $ScriptUrl -UseBasicParsing).Content
        }
        catch {
            throw "Kurulum betigi indirilemedi: $($_.Exception.Message)"
        }
        Set-Content -Path $tmpScript -Value $scriptText -Encoding UTF8
        $elevatedArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$tmpScript`"", '-SelfElevated')
        if ($Russia) { $elevatedArgs += '-Russia' }
        $proc = Start-Process -FilePath 'powershell.exe' `
            -ArgumentList $elevatedArgs `
            -Verb RunAs -Wait -PassThru
        if ($proc.ExitCode -ne 0) {
            Write-Host "Kurulum basarisiz oldu (cikis kodu: $($proc.ExitCode))." -ForegroundColor Red
        }
    }
    catch {
        Write-Host "HATA: $($_.Exception.Message)" -ForegroundColor Red
        Write-Host 'PowerShell penceresini yonetici olarak acip komutu tekrar calistirabilirsiniz.' -ForegroundColor Yellow
    }
    finally {
        Remove-Item -LiteralPath $tmpScript -Force -ErrorAction SilentlyContinue
    }
    return
}

$tempDir = $null
try {
    # --- System checks -----------------------------------------------------
    if (-not [Environment]::Is64BitOperatingSystem) {
        throw 'DiscordDirect yalnizca 64-bit Windows (x64) uzerinde calisir.'
    }
    $arch = $env:PROCESSOR_ARCHITECTURE
    if ($arch -eq 'x86' -and $env:PROCESSOR_ARCHITEW6432) { $arch = $env:PROCESSOR_ARCHITEW6432 }
    if ($arch -ne 'AMD64') {
        throw "Desteklenmeyen islemci mimarisi: $arch. Bu surum Windows x64 icindir."
    }
    $build = [Environment]::OSVersion.Version.Build
    if ($build -lt 17763) {
        throw "Windows 10 1809 (build 17763) veya daha yeni bir Windows surumu gerekli. Algilanan build: $build"
    }
    $osName = if ($build -ge 22000) { 'Windows 11' } else { 'Windows 10' }
    Write-Host "$osName (build $build, x64) uygun." -ForegroundColor Green

    # --- Download latest stable release ------------------------------------
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{
        'User-Agent' = 'DiscordDirect-Installer'
        'Accept'     = 'application/vnd.github+json'
    }
    Write-Host 'En son kararli surum bilgisi aliniyor...'
    try {
        $release = Invoke-RestMethod -Uri $ApiUrl -Headers $headers
    }
    catch {
        $statusCode = $null
        if ($_.Exception.Response) {
            try { $statusCode = [int]$_.Exception.Response.StatusCode } catch { }
        }
        if ($statusCode -eq 404) {
            throw 'Henuz yayinlanmis bir DiscordDirect surumu bulunamadi. Lutfen daha sonra tekrar deneyin.'
        }
        throw "GitHub Releases bilgisi alinamadi. Internet baglantinizi kontrol edin. Ayrinti: $($_.Exception.Message)"
    }
    if (-not $release -or -not $release.assets) {
        throw 'Yayinlanmis bir DiscordDirect surumu bulunamadi.'
    }
    $versionText = if ($release.tag_name) { [string]$release.tag_name } else { 'bilinmiyor' }
    $zipAsset = $release.assets | Where-Object { $_.name -eq 'DiscordDirect-win64.zip' } | Select-Object -First 1
    $sumAsset = $release.assets | Where-Object { $_.name -eq 'SHA256SUMS.txt' } | Select-Object -First 1
    if (-not $zipAsset) { throw 'Surumde DiscordDirect-win64.zip dosyasi bulunamadi.' }
    if (-not $sumAsset) { throw 'Surumde SHA256SUMS.txt dosyasi bulunamadi. Dosya butunlugu dogrulanamadigi icin kurulum durduruldu.' }

    Write-Host "Surum $versionText indiriliyor..."
    $tempDir = Join-Path ([IO.Path]::GetTempPath()) ("DiscordDirect-install-" + [Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $tempDir -Force | Out-Null
    $zipPath = Join-Path $tempDir 'DiscordDirect-win64.zip'
    $sumPath = Join-Path $tempDir 'SHA256SUMS.txt'
    $extractDir = Join-Path $tempDir 'extracted'
    Invoke-WebRequest -Uri $zipAsset.browser_download_url -OutFile $zipPath -UseBasicParsing -Headers @{ 'User-Agent' = 'DiscordDirect-Installer' }
    Invoke-WebRequest -Uri $sumAsset.browser_download_url -OutFile $sumPath -UseBasicParsing -Headers @{ 'User-Agent' = 'DiscordDirect-Installer' }

    # --- Verify SHA-256 checksums ------------------------------------------
    $sums = @{}
    foreach ($line in (Get-Content -LiteralPath $sumPath)) {
        if ($line -match '^\s*([0-9a-fA-F]{64})\s+[* ]?(.+?)\s*$') {
            $sums[$Matches[2]] = $Matches[1].ToLowerInvariant()
        }
    }
    function Assert-Sha256 {
        param([string]$Path, [string]$Expected, [string]$Label)
        if (-not $Expected) { throw "SHA-256 kaydi bulunamadi: $Label" }
        $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($actual -ne $Expected.ToLowerInvariant()) {
            throw "SHA-256 dogrulamasi basarisiz: $Label (beklenen $Expected, bulunan $actual). Kurulum durduruldu."
        }
    }
    if (-not $sums.ContainsKey('DiscordDirect-win64.zip')) {
        throw 'SHA256SUMS.txt icinde DiscordDirect-win64.zip kaydi yok.'
    }
    Assert-Sha256 -Path $zipPath -Expected $sums['DiscordDirect-win64.zip'] -Label 'DiscordDirect-win64.zip'
    Write-Host 'Arsiv SHA-256 dogrulamasi basarili.' -ForegroundColor Green

    Expand-Archive -LiteralPath $zipPath -DestinationPath $extractDir -Force
    foreach ($name in $RequiredFiles) {
        $filePath = Join-Path $extractDir $name
        if (-not (Test-Path -LiteralPath $filePath)) {
            throw "Arsivde gerekli dosya yok: $name"
        }
        if (-not $sums.ContainsKey($name)) {
            throw "SHA256SUMS.txt icinde $name kaydi yok."
        }
        Assert-Sha256 -Path $filePath -Expected $sums[$name] -Label $name
    }
    Write-Host 'Tum dosyalarin SHA-256 dogrulamasi basarili.' -ForegroundColor Green

    # --- Stop existing service/process (idempotent reinstall) --------------
    $existing = Get-Service -Name $ServiceName -ErrorAction SilentlyContinue
    if ($existing) {
        if ($existing.Status -ne 'Stopped') {
            Write-Host 'Mevcut DiscordDirect servisi durduruluyor...'
            Stop-Service -Name $ServiceName -Force
            $existing.WaitForStatus('Stopped', [TimeSpan]::FromSeconds(15))
        }
    }
    Get-Process -Name 'DiscordDirect' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 300

    # --- Copy files ---------------------------------------------------------
    if (-not (Test-Path -LiteralPath $InstallDir)) {
        New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
    }
    foreach ($name in $RequiredFiles) {
        $source = Join-Path $extractDir $name
        $target = Join-Path $InstallDir $name
        $targetDir = Split-Path -Parent $target
        if (-not (Test-Path -LiteralPath $targetDir)) {
            New-Item -ItemType Directory -Path $targetDir -Force | Out-Null
        }
        $copied = $false
        for ($i = 0; $i -lt 10; $i++) {
            try {
                Copy-Item -LiteralPath $source -Destination $target -Force
                $copied = $true
                break
            }
            catch {
                Start-Sleep -Milliseconds 500
            }
        }
        if (-not $copied) {
            throw "Dosya kopyalanamadi (dosya kullanimda olabilir): $name"
        }
    }

    # Remember the active profile so update/autofix keep Russia DNS mode.
    $modeValue = if ($Russia) { 'russia' } else { 'standard' }
    Set-Content -LiteralPath (Join-Path $InstallDir 'MODE.txt') -Value $modeValue -Encoding ASCII

    # --- Register and start the Windows service ----------------------------
    $exePath = Join-Path $InstallDir 'DiscordDirect.exe'
    $serviceArgs = if ($Russia) { ' --russia' } else { '' }
    $binPath = "`"$exePath`"$serviceArgs"
    $serviceDesc = if ($Russia) {
        'DiscordDirect - Discord baglantilari icin hostlist tabanli DPI atlatma servisi (Rusya DNS modu)'
    } else {
        'DiscordDirect - Discord baglantilari icin hostlist tabanli DPI atlatma servisi'
    }
    if ($existing) {
        Write-Host 'Servis yapilandirmasi guncelleniyor...'
        & sc.exe config $ServiceName 'binPath=' $binPath 'start=' 'auto' 'DisplayName=' 'DiscordDirect' | Out-Null
    }
    else {
        Write-Host 'DiscordDirect servisi olusturuluyor...'
        New-Service -Name $ServiceName -BinaryPathName $binPath -DisplayName 'DiscordDirect' `
            -Description $serviceDesc `
            -StartupType Automatic | Out-Null
    }
    & sc.exe failure $ServiceName 'reset=' '86400' 'actions=' 'restart/5000/restart/10000/restart/30000' | Out-Null
    & sc.exe description $ServiceName $serviceDesc | Out-Null

    Start-Service -Name $ServiceName
    $svc = Get-Service -Name $ServiceName
    try { $svc.WaitForStatus('Running', [TimeSpan]::FromSeconds(20)) }
    catch { throw 'DiscordDirect servisi baslatilamadi. Olay Gunlugu (Event Viewer) kayitlarini kontrol edin.' }

    Add-InstallDirToMachinePath -Dir (Join-Path $InstallDir 'bin')

    Write-Host ''
    Write-Host "DiscordDirect $versionText kuruldu ve calisiyor." -ForegroundColor Green
    Write-Host "Kurulum klasoru: $InstallDir"
    if ($Russia) {
        Write-Host 'Rusya modu etkin: yalnizca Discord DNS sorgulari Yandex DNS adresine yonlendirilir.' -ForegroundColor Yellow
        Write-Host 'Adresler: 77.88.8.8:1253 (IPv4) / 2a02:6b8::feed:0ff:1253 (IPv6). Windows DNS ayarlari degismez.'
    }
    Write-Host 'Discord uygulamasini normal kisayolundan acabilirsiniz. Ekstra pencere acilmaz.'
    Write-Host 'Yeni bir terminalde discordirect update / test / status komutlarini kullanabilirsiniz.'
    Write-Host "Komut klasoru PATH ortamina eklendi: $(Join-Path $InstallDir 'bin')"
    Write-Host "Kaldirmak icin: irm https://raw.githubusercontent.com/$Repo/main/uninstall.ps1 | iex"
}
catch {
    Write-Host "HATA: $($_.Exception.Message)" -ForegroundColor Red
    if ($SelfElevated) {
        Read-Host 'Kapatmak icin Enter tusuna basin' | Out-Null
    }
    exit 1
}
finally {
    if ($tempDir -and (Test-Path -LiteralPath $tempDir)) {
        Remove-Item -LiteralPath $tempDir -Recurse -Force -ErrorAction SilentlyContinue
    }
}
