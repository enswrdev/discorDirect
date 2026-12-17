# DiscordDirect Russia profile installer
# Usage: irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/install-russia.ps1 | iex
#
# This profile keeps the hostlist-only Discord filter and adds DNS redirection
# only for DNS queries whose QNAME matches the Discord hostlist. Queries go to
# Yandex DNS on port 1253 (77.88.8.8 / 2a02:6b8::feed:0ff), matching the
# DNS-redirection technique used by upstream GoodbyeDPI's Russia script.
# Windows DNS settings are not changed and other DNS queries pass unchanged.
$ErrorActionPreference = 'Stop'
$InstallScriptUrl = 'https://raw.githubusercontent.com/enswrdev/discorDirect/main/install.ps1'

try {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $installScript = (Invoke-WebRequest -Uri $InstallScriptUrl -UseBasicParsing).Content
    & ([scriptblock]::Create($installScript)) -Russia
}
catch {
    Write-Host "HATA: $($_.Exception.Message)" -ForegroundColor Red
}
