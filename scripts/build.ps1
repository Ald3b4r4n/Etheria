<#
.SYNOPSIS
  Testa e compila o Etheria (Android e Windows) pelo Gradle, põe os pacotes em dist\ e apaga todo
  resíduo de build. Sem Android Studio, aparelho ou emulador.

.EXAMPLE
  .\scripts\build.ps1                 # versão do gradle.properties
  .\scripts\build.ps1 -KeepBuild      # mantém os arquivos intermediários (compila mais rápido depois)
#>
param(
    [string]$Version,
    [switch]$KeepBuild
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if (-not $Version) {
    $Version = (Select-String -Path gradle.properties -Pattern '^etheria\.version=(.+)$').Matches[0].Groups[1].Value.Trim()
}
if (-not (Test-Path keystore.properties)) {
    throw 'keystore.properties não encontrado: o APK de release precisa ser assinado.'
}
# O Android SDK: local.properties ou ANDROID_HOME. O JDK 17 pode estar dentro dele.
$sdk = $env:ANDROID_HOME
if (Test-Path local.properties) {
    $line = Select-String -Path local.properties -Pattern '^sdk\.dir=(.+)$' | Select-Object -First 1
    if ($line) { $sdk = $line.Matches[0].Groups[1].Value.Trim() -replace '\\\\', '\' -replace '\\:', ':' }
}
if (-not $env:JAVA_HOME -and $sdk) {
    $jdk = Get-ChildItem (Join-Path $sdk 'jdk17') -Directory -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($jdk) { $env:JAVA_HOME = $jdk.FullName }
}
# Arquivos temporários no mesmo disco do projeto.
$temp = Join-Path $root 'build\tmp'
New-Item -ItemType Directory -Force $temp | Out-Null
$env:TEMP = $temp
$env:TMP = $temp

Write-Host "==> Etheria $Version" -ForegroundColor Cyan
if (Test-Path dist) { Remove-Item dist -Recurse -Force }
New-Item -ItemType Directory dist | Out-Null

& .\gradlew.bat "-Petheria.version=$Version" --console=plain :core:test :android:assembleRelease :desktop:packageExe :desktop:packagePortable
if ($LASTEXITCODE -ne 0) { throw 'Falha na build do Gradle.' }

$exe = Get-ChildItem desktop\build\compose\binaries\main*\exe -Filter *.exe | Select-Object -First 1
Copy-Item android\build\outputs\apk\release\*.apk "dist\Etheria-v$Version-android-arm64.apk"
Copy-Item $exe.FullName "dist\Etheria-v$Version-windows-setup.exe"
Copy-Item "desktop\build\portable\Etheria-v$Version-Windows-x64.zip" dist\

Get-ChildItem dist | ForEach-Object {
    "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower())  $($_.Name)"
} | Set-Content dist\SHA256SUMS.txt -Encoding ascii

if (-not $KeepBuild) {
    & .\gradlew.bat --stop | Out-Null
    foreach ($r in '.gradle', '.kotlin', 'build', 'core\build', 'ui\build', 'desktop\build', 'android\build', 'android\.cxx') {
        if (Test-Path $r) { Remove-Item $r -Recurse -Force }
    }
}

Write-Host "`n==> Pacotes em dist\:" -ForegroundColor Green
Get-ChildItem dist | Format-Table Name, @{ n = 'MB'; e = { [math]::Round($_.Length / 1MB, 1) } } -AutoSize
