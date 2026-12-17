# DiscordDirect updater
# Used by: discordirect update
$ErrorActionPreference = 'Stop'
$Repo = 'enswrdev/discorDirect'
$InstallScriptUrl = "https://raw.githubusercontent.com/$Repo/main/install.ps1"
$ApiUrl = "https://api.github.com/repos/$Repo/releases/latest"
$InstallDir = Join-Path $env:ProgramFiles 'DiscordDirect'
$VersionFile = Join-Path $InstallDir 'VERSION.txt'
$ModeFile = Join-Path $InstallDir 'MODE.txt'

function ConvertTo-DdVersion {
    param([string]$Text)
    if (-not $Text) { return $null }
    $clean = ($Text.Trim() -replace '^[vV]', '')
    try { return [version]$clean } catch { return $null }
}

function Get-InstalledVersionText {
    if (-not (Test-Path -LiteralPath $VersionFile)) { return $null }
    $line = Get-Content -LiteralPath $VersionFile -TotalCount 1
    if ($line -match '^DiscordDirect\s+(\S+)') {
        return $Matches[1]
    }
    return ($line -replace '^DiscordDirect\s*', '').Trim()
}

try {
    $installedText = Get-InstalledVersionText
    if (-not $installedText) {
        throw "DiscordDirect kurulu gorunmuyor ($VersionFile bulunamadi). Once install.ps1 ile kurun."
    }
    $installedVersion = ConvertTo-DdVersion $installedText

    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{
        'User-Agent' = 'DiscordDirect-Updater'
        'Accept'     = 'application/vnd.github+json'
    }
    Write-Host 'En son surum kontrol ediliyor...'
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
    if (-not $release -or -not $release.tag_name) {
        throw 'Yayinlanmis bir DiscordDirect surumu bulunamadi.'
    }
    $latestText = ([string]$release.tag_name).TrimStart('v', 'V')
    $latestVersion = ConvertTo-DdVersion $latestText

    if ($installedVersion -and $latestVersion -and $installedVersion -ge $latestVersion) {
        Write-Host "DiscordDirect zaten guncel: v$installedText (en son kararli surum: v$latestText)." -ForegroundColor Green
        return
    }

    $isRussia = $false
    if (Test-Path -LiteralPath $ModeFile) {
        try { $isRussia = ((Get-Content -LiteralPath $ModeFile -TotalCount 1).Trim() -ieq 'russia') } catch { }
    }

    Write-Host "Yeni surum bulundu: v$installedText -> v$latestText" -ForegroundColor Yellow
    Write-Host 'Guncelleme kuruluyor (yonetici yetkisi gerekebilir)...'
    $installScript = (Invoke-WebRequest -Uri $InstallScriptUrl -UseBasicParsing).Content
    $installBlock = [scriptblock]::Create($installScript)
    if ($isRussia) { & $installBlock -Russia } else { & $installBlock }

    $afterText = Get-InstalledVersionText
    $afterVersion = ConvertTo-DdVersion $afterText
    if ($afterText -and $afterVersion -and $latestVersion -and $afterVersion -ge $latestVersion) {
        Write-Host "Guncelleme tamamlandi. Kurulu surum: v$afterText" -ForegroundColor Green
    }
    else {
        throw 'Guncelleme tamamlanmadi. Yonetici izni verilmemis veya kurulum basarisiz olmus olabilir.'
    }
}
catch {
    Write-Host "HATA: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
