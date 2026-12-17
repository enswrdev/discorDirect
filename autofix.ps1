# DiscordDirect autofix
# Used by: discordirect autofix
# Repairs files, service configuration, PATH entry and active profile by
# reinstalling the latest verified stable release.
$ErrorActionPreference = 'Stop'
$Repo = 'enswrdev/discorDirect'
$InstallScriptUrl = "https://raw.githubusercontent.com/$Repo/main/install.ps1"
$ApiUrl = "https://api.github.com/repos/$Repo/releases/latest"
$InstallDir = Join-Path $env:ProgramFiles 'DiscordDirect'
$ModeFile = Join-Path $InstallDir 'MODE.txt'
$VersionFile = Join-Path $InstallDir 'VERSION.txt'
$RequiredFiles = @('DiscordDirect.exe', 'WinDivert.dll', 'WinDivert64.sys', 'discord-hosts.txt', 'LICENSE', 'VERSION.txt', 'bin\discordirect.cmd')

function ConvertTo-DdVersion {
    param([string]$Text)
    if (-not $Text) { return $null }
    $clean = ($Text.Trim() -replace '^[vV]', '')
    try { return [version]$clean } catch { return $null }
}

function Get-InstalledVersionText {
    if (-not (Test-Path -LiteralPath $VersionFile)) { return $null }
    $line = Get-Content -LiteralPath $VersionFile -TotalCount 1
    if ($line -match '^DiscordDirect\s+(\S+)') { return $Matches[1] }
    return ($line -replace '^DiscordDirect\s*', '').Trim()
}

try {
    Write-Host 'DiscordDirect otomatik onarim baslatiliyor...'
    Write-Host 'Kurulum dosyalari, servis, PATH girdisi ve profil en son surumle onarilacak.'

    $isRussia = $false
    if (Test-Path -LiteralPath $ModeFile) {
        try { $isRussia = ((Get-Content -LiteralPath $ModeFile -TotalCount 1).Trim() -ieq 'russia') } catch { }
    }

    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{
        'User-Agent' = 'DiscordDirect-Autofix'
        'Accept'     = 'application/vnd.github+json'
    }
    try {
        $release = Invoke-RestMethod -Uri $ApiUrl -Headers $headers
    }
    catch {
        $statusCode = $null
        if ($_.Exception.Response) {
            try { $statusCode = [int]$_.Exception.Response.StatusCode } catch { }
        }
        if ($statusCode -eq 404) {
            throw 'Henuz yayinlanmis bir DiscordDirect surumu bulunamadi.'
        }
        throw "GitHub Releases bilgisi alinamadi. Ayrinti: $($_.Exception.Message)"
    }
    if (-not $release -or -not $release.tag_name) {
        throw 'Yayinlanmis bir DiscordDirect surumu bulunamadi.'
    }
    $latestText = ([string]$release.tag_name).TrimStart('v', 'V')
    $latestVersion = ConvertTo-DdVersion $latestText

    $installScript = (Invoke-WebRequest -Uri $InstallScriptUrl -UseBasicParsing).Content
    $installBlock = [scriptblock]::Create($installScript)
    if ($isRussia) { & $installBlock -Russia } else { & $installBlock }

    $missing = @()
    foreach ($name in $RequiredFiles) {
        if (-not (Test-Path -LiteralPath (Join-Path $InstallDir $name))) { $missing += $name }
    }
    if ($missing.Count -gt 0) {
        throw "Onarim sonrasi eksik dosyalar var: $($missing -join ', ')"
    }
    $svc = Get-Service -Name DiscordDirect -ErrorAction SilentlyContinue
    if (-not $svc -or $svc.Status -ne 'Running') {
        throw 'Onarim sonrasi DiscordDirect servisi calismiyor. Yonetici izni verildiginden ve antivirus engellemediginden emin olun.'
    }
    $afterText = Get-InstalledVersionText
    $afterVersion = ConvertTo-DdVersion $afterText
    if ($latestVersion -and $afterVersion -and $afterVersion -lt $latestVersion) {
        throw "Onarim tamamlanmadi: kurulu surum v$afterText, beklenen v$latestText. Yonetici izni verilmemis olabilir."
    }
    $modeLabel = if ($isRussia) { 'Rusya DNS modu' } else { 'standart mod' }
    Write-Host "Autofix tamamlandi. Servis: Running | Surum: v$afterText | Profil: $modeLabel" -ForegroundColor Green
}
catch {
    Write-Host "HATA: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
