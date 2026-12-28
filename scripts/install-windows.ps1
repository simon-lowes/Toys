param(
    [string]$SourceDir = $PSScriptRoot
)

$ErrorActionPreference = "Stop"

$vst3Dst = "$env:CommonProgramFiles\VST3\Toys"
$clapDst = "$env:CommonProgramFiles\CLAP\Toys"

New-Item -ItemType Directory -Force -Path $vst3Dst | Out-Null
New-Item -ItemType Directory -Force -Path $clapDst | Out-Null

$vst3Items = @()
if (Test-Path "$SourceDir\VST3") { $vst3Items += Get-ChildItem "$SourceDir\VST3" -Filter "*.vst3" }
$vst3Items += Get-ChildItem "$SourceDir" -Filter "*.vst3" -ErrorAction SilentlyContinue

$clapItems = @()
if (Test-Path "$SourceDir\CLAP") { $clapItems += Get-ChildItem "$SourceDir\CLAP" -Filter "*.clap" }
$clapItems += Get-ChildItem "$SourceDir" -Filter "*.clap" -ErrorAction SilentlyContinue

Write-Host "==> Installing TOYS plugins for Windows..."
foreach ($item in $vst3Items) {
    $dest = Join-Path $vst3Dst $item.Name
    if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
    Copy-Item $item.FullName $dest -Recurse -Force
}
foreach ($item in $clapItems) {
    $dest = Join-Path $clapDst $item.Name
    if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
    Copy-Item $item.FullName $dest -Recurse -Force
}

Write-Host "==> Installed $($vst3Items.Count) VST3 and $($clapItems.Count) CLAP plugins."
Write-Host "    VST3 folder: $vst3Dst"
Write-Host "    CLAP folder: $clapDst"
Write-Host "    Restart your DAW to rescan."
