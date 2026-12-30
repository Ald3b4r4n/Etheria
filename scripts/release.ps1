<#
.SYNOPSIS
  Publica os pacotes de dist\ como release no GitHub (requer gh autenticado).
  Rode .\scripts\build.ps1 antes. As notas saem da seção da versão no CHANGELOG.md.
#>
param(
    [string]$Version
)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
if (-not $Version) {
    $Version = (Select-String -Path gradle.properties -Pattern '^etheria\.version=(.+)$').Matches[0].Groups[1].Value.Trim()
}
$files = @(Get-ChildItem dist -File -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName })
if ($files.Count -ne 4) { throw 'dist\ não tem os 4 arquivos da release: rode .\scripts\build.ps1 primeiro.' }

$section = (Get-Content CHANGELOG.md -Raw -Encoding utf8) -split '(?m)^## ' |
    Where-Object { $_ -match "^\[$([regex]::Escape($Version))\]" } | Select-Object -First 1
if (-not $section) { throw "CHANGELOG.md não tem a seção [$Version]." }
$notes = New-TemporaryFile
try {
    ($section -split "`n", 2)[1].Trim() | Set-Content $notes -Encoding utf8
    gh release create "v$Version" @files --title "Etheria $Version" --notes-file $notes --latest
    if ($LASTEXITCODE -ne 0) { throw 'O gh não conseguiu publicar a release.' }
} finally {
    Remove-Item $notes -Force
}
