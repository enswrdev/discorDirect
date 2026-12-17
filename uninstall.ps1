# DiscordDirect uninstaller
# Usage: irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/uninstall.ps1 | iex
param(
    [switch]$SelfElevated
)

$ErrorActionPreference = 'Stop'
$Repo = 'enswrdev/discorDirect'
$ScriptUrl = "https://raw.githubusercontent.com/$Repo/main/uninstall.ps1"
$ServiceName = 'DiscordDirect'
$InstallDir = Join-Path $env:ProgramFiles 'DiscordDirect'

function Test-IsAdmin {
    $id = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($id)
    return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

function Remove-InstallDirFromMachinePath {
    param([string]$Dir)
    $entry = $Dir.TrimEnd('\')
    $machinePath = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    if ($null -eq $machinePath) { return $false }
    $kept = @()
    $removed = $false
    foreach ($part in ($machinePath -split ';')) {
        $candidate = $part.Trim().Trim('"').TrimEnd('\')
        if ($candidate.Length -gt 0 -and $candidate -ieq $entry) {
            $removed = $true
        }
        else {
            $kept += $part
        }
    }
    if ($removed) {
        [Environment]::SetEnvironmentVariable('Path', ($kept -join ';'), 'Machine')
    }
    return $removed
}

if (-not (Test-IsAdmin)) {
    Write-Host 'DiscordDirect kaldirma islemi yonetici yetkisi gerektirir. UAC izni isteniyor...' -ForegroundColor Yellow
    $tmpScript = Join-Path ([IO.Path]::GetTempPath()) ("DiscordDirect-uninstall-" + [Guid]::NewGuid().ToString('N') + '.ps1')
    try {
        try {
            [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
            $scriptText = (Invoke-WebRequest -Uri $ScriptUrl -UseBasicParsing).Content
        }
        catch {
            throw "Kaldirma betigi indirilemedi: $($_.Exception.Message)"
        }
        Set-Content -Path $tmpScript -Value $scriptText -Encoding UTF8
        $proc = Start-Process -FilePath 'powershell.exe' `
            -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$tmpScript`"", '-SelfElevated') `
            -Verb RunAs -Wait -PassThru
        if ($proc.ExitCode -ne 0) {
            Write-Host "Kaldirma basarisiz oldu (cikis kodu: $($proc.ExitCode))." -ForegroundColor Red
        }
    }
    catch {
        Write-Host "HATA: $($_.Exception.Message)" -ForegroundColor Red
    }
    finally {
        Remove-Item -LiteralPath $tmpScript -Force -ErrorAction SilentlyContinue
    }
    return
}

try {
    $found = $false

    # Remove only the DiscordDirect service. Other GoodbyeDPI/WinDivert
    # installations and all Windows network/DNS settings are left untouched.
    $svc = Get-Service -Name $ServiceName -ErrorAction SilentlyContinue
    if ($svc) {
        $found = $true
        if ($svc.Status -ne 'Stopped') {
            Write-Host 'DiscordDirect servisi durduruluyor...'
            Stop-Service -Name $ServiceName -Force -ErrorAction SilentlyContinue
            try { $svc.WaitForStatus('Stopped', [TimeSpan]::FromSeconds(15)) } catch { }
        }
        Write-Host 'DiscordDirect servisi kaldiriliyor...'
        & sc.exe delete $ServiceName | Out-Null
        Start-Sleep -Milliseconds 500
    }

    Get-Process -Name 'DiscordDirect' -ErrorAction SilentlyContinue | ForEach-Object {
        $found = $true
        Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue
    }
    Start-Sleep -Milliseconds 300

    $pathRemoved = Remove-InstallDirFromMachinePath -Dir (Join-Path $InstallDir 'bin')
    if (Remove-InstallDirFromMachinePath -Dir $InstallDir) { $pathRemoved = $true }
    if ($pathRemoved) {
        $found = $true
        Write-Host 'DiscordDirect PATH girdisi kaldirildi.'
    }

    if (Test-Path -LiteralPath $InstallDir) {
        $found = $true
        Write-Host "Kurulum dosyalari siliniyor: $InstallDir"
        $removed = $false
        for ($i = 0; $i -lt 10; $i++) {
            try {
                Remove-Item -LiteralPath $InstallDir -Recurse -Force
                $removed = $true
                break
            }
            catch {
                Start-Sleep -Milliseconds 500
            }
        }
        if (-not $removed) {
            throw "Kurulum klasoru silinemedi (dosyalar hala kullanimda olabilir): $InstallDir"
        }
    }

    if ($found) {
        Write-Host ''
        Write-Host 'DiscordDirect kaldirildi. Windows ag ve DNS ayarlari degistirilmedi.' -ForegroundColor Green
    }
    else {
        Write-Host 'DiscordDirect kurulu degil. Yapilacak islem yok.' -ForegroundColor Yellow
    }
}
catch {
    Write-Host "HATA: $($_.Exception.Message)" -ForegroundColor Red
    if ($SelfElevated) {
        Read-Host 'Kapatmak icin Enter tusuna basin' | Out-Null
    }
    exit 1
}
