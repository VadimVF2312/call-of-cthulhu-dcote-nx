param(
    [Parameter(Mandatory = $true)]
    [string]$Tag,

    [string]$Title = "",
    [string]$Notes = "",
    [string]$NotesFile = "",
    [string]$NroPath = "",
    [string]$OutDir = "",
    [switch]$Draft,
    [switch]$Prerelease,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"

function Fail([string]$Message) {
    Write-Error $Message
    exit 1
}

$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $root

if ([string]::IsNullOrWhiteSpace($NroPath)) {
    $NroPath = Join-Path $root "switch_sd\switch\callofcthulhu\callofcthulhu.nro"
}
if (-not (Test-Path -LiteralPath $NroPath)) {
    Fail "NRO not found: $NroPath`nBuild it first with build_nro.bat / build_nro.sh."
}
$NroPath = (Resolve-Path -LiteralPath $NroPath).Path

$gh = Get-Command gh -ErrorAction SilentlyContinue
if (-not $gh) {
    $ghPath = "C:\Program Files\GitHub CLI\gh.exe"
    if (Test-Path -LiteralPath $ghPath) { $gh = $ghPath } else { Fail "gh (GitHub CLI) not found in PATH." }
} else {
    $gh = $gh.Source
}

if ([string]::IsNullOrWhiteSpace($Title)) { $Title = "Call of Cthulhu: DCotE NX $Tag" }

if ([string]::IsNullOrWhiteSpace($OutDir)) { $OutDir = Join-Path $root "out\release" }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$zipName = "CallOfCthulhu-NX-$Tag-switch.zip"
$zipPath = Join-Path $OutDir $zipName
$nroAssetName = "callofcthulhu-$Tag.nro"
$nroAssetPath = Join-Path $OutDir $nroAssetName

# Package the SD card layout with forward-slash zip entries:
#   switch/callofcthulhu/callofcthulhu.nro
#   switch/callofcthulhu/game/   (empty placeholder; user copies extracted game here)
Add-Type -AssemblyName System.IO.Compression.FileSystem
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
$zip = [System.IO.Compression.ZipFile]::Open($zipPath, 'Create')
try {
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
        $zip, $NroPath, 'switch/callofcthulhu/callofcthulhu.nro',
        [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    [void]$zip.CreateEntry('switch/callofcthulhu/game/')
} finally {
    $zip.Dispose()
}

Copy-Item -LiteralPath $NroPath -Destination $nroAssetPath -Force

$nro = Get-Item -LiteralPath $NroPath
$zipInfo = Get-Item -LiteralPath $zipPath
Write-Host "NRO:     $($nro.FullName) ($([math]::Round($nro.Length / 1MB, 2)) MB)"
Write-Host "Package: $($zipInfo.FullName) ($([math]::Round($zipInfo.Length / 1MB, 2)) MB)"
Write-Host "Asset:   $nroAssetPath"
Write-Host "Tag:     $Tag"
Write-Host "Title:   $Title"

# Make target repo explicit (works even when gh default repo is ambiguous).
$repoArgs = @()
$repoUrl = (& git remote get-url origin 2>$null)
if ($LASTEXITCODE -eq 0 -and -not [string]::IsNullOrWhiteSpace($repoUrl)) {
    $repoUrl = $repoUrl.Trim()
    if ($repoUrl -match 'github\.com[:/](?<slug>[^/]+/[^/.]+?)(?:\.git)?$') {
        $repoArgs = @("--repo", $Matches['slug'])
    } else {
        $repoArgs = @("--repo", $repoUrl)
    }
}

$notesArgs = @()
if (-not [string]::IsNullOrWhiteSpace($NotesFile)) {
    $notesArgs = @("--notes-file", $NotesFile)
} elseif (-not [string]::IsNullOrWhiteSpace($Notes)) {
    $notesArgs = @("--notes", $Notes)
}

$ErrorActionPreference = "Continue"
$null = & $gh release view $Tag @repoArgs 2>$null
$exists = ($LASTEXITCODE -eq 0)
$ErrorActionPreference = "Stop"

if ($exists) {
    $uploadArgs = @("release", "upload", $Tag, $zipPath, $nroAssetPath, "--clobber") + $repoArgs
    $editArgs = @("release", "edit", $Tag, "--title", $Title)
    if ($Draft) { $editArgs += "--draft" }
    if ($Prerelease) { $editArgs += "--prerelease" }
    if ($notesArgs.Count -gt 0) { $editArgs += $notesArgs }
    $editArgs += $repoArgs

    if ($DryRun) {
        Write-Host ""
        Write-Host "Dry run. Release $Tag exists; would run:"
        Write-Host "$gh $($uploadArgs -join ' ')"
        Write-Host "$gh $($editArgs -join ' ')"
        exit 0
    }

    Write-Host ""
    Write-Host "Updating existing GitHub release $Tag..."
    & $gh @uploadArgs
    if ($LASTEXITCODE -ne 0) { Fail "gh release upload failed with exit code $LASTEXITCODE" }
    & $gh @editArgs
    if ($LASTEXITCODE -ne 0) { Fail "gh release edit failed with exit code $LASTEXITCODE" }
} else {
    $ghArgs = @("release", "create", $Tag, $zipPath, $nroAssetPath, "--title", $Title)
    if ($Draft) { $ghArgs += "--draft" }
    if ($Prerelease) { $ghArgs += "--prerelease" }
    if ($notesArgs.Count -gt 0) {
        $ghArgs += $notesArgs
    } else {
        $ghArgs += "--generate-notes"
    }
    $ghArgs += $repoArgs

    if ($DryRun) {
        Write-Host ""
        Write-Host "Dry run. Would run:"
        Write-Host "$gh $($ghArgs -join ' ')"
        exit 0
    }

    Write-Host ""
    Write-Host "Creating GitHub release..."
    & $gh @ghArgs
    if ($LASTEXITCODE -ne 0) { Fail "gh release create failed with exit code $LASTEXITCODE" }
}
Write-Host "Done."
