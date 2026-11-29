param(
    [ValidatePattern('^COM[0-9]+$')]
    [string]$Port = 'COM3',
    [ValidateSet('USB', 'BLE')]
    [string]$Transport = 'USB',
    [string]$ScriptFile = 'payload.txt',
    [switch]$ValidateOnly,
    [switch]$GenerateOnly
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$scriptsDir = Join-Path $repoRoot 'scripts'
$targetName = if ($Transport -eq 'USB') { 'notepad.txt' } else { 'hello.txt' }
$targetPath = Join-Path $scriptsDir $targetName
$sourcePath = if ([System.IO.Path]::IsPathRooted($ScriptFile)) {
    $ScriptFile
} else {
    Join-Path $repoRoot $ScriptFile
}

$parserHeader = Get-Content -LiteralPath (Join-Path $repoRoot 'firmware/components/module_hid/include/ducky_script.h') -Raw
function Get-ParserLimit {
    param([string]$Name)
    $pattern = '(?m)^#define\s+' + [regex]::Escape($Name) + '\s+([0-9]+)\s*$'
    $match = [regex]::Match($parserHeader, $pattern)
    if (-not $match.Success) { throw "Cannot read $Name from firmware/components/module_hid/include/ducky_script.h" }
    return [int]::Parse($match.Groups[1].Value)
}
$maxScriptBytes = Get-ParserLimit 'OCTOPUS_MAX_SCRIPT_BYTES'
$maxLineBytes = Get-ParserLimit 'OCTOPUS_MAX_LINE_BYTES'

function Invoke-Checked {
    param([string]$Program, [string[]]$CommandArgs)
    & $Program @CommandArgs
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with exit code $LASTEXITCODE" }
}

function Assert-ScriptBytes {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "Script file not found: $Path"
    }
    $bytes = [System.IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 1 -or $bytes.Length -gt $maxScriptBytes) {
        throw "Script size out of range: $($bytes.Length) bytes (max $maxScriptBytes): $Path"
    }
    if ($bytes -contains 0) { throw "Script must be plain text without NUL bytes: $Path" }
    $lineStart = 0
    $lineNumber = 1
    for ($index = 0; $index -le $bytes.Length; $index++) {
        if ($index -lt $bytes.Length -and $bytes[$index] -ne 10) { continue }
        if ($index -eq $bytes.Length -and $lineStart -eq $bytes.Length) { break }
        $lineBytes = $index - $lineStart
        if ($lineBytes -gt 0 -and $bytes[$index - 1] -eq 13) { --$lineBytes }
        if ($lineBytes -gt $maxLineBytes) {
            $tokenStart = $lineStart
            $lineEnd = $lineStart + $lineBytes
            while ($tokenStart -lt $lineEnd -and $bytes[$tokenStart] -in @(9, 32)) { ++$tokenStart }
            $tokenEnd = $tokenStart
            while ($tokenEnd -lt $lineEnd -and $bytes[$tokenEnd] -notin @(9, 32)) { ++$tokenEnd }
            if ($tokenEnd -gt $tokenStart) {
                $command = [System.Text.Encoding]::ASCII.GetString($bytes, $tokenStart,
                    $tokenEnd - $tokenStart).ToUpperInvariant()
                if ($command -notin @('REM', 'STRING', 'STRINGLN')) {
                    throw "Command line $lineNumber too long: $lineBytes bytes (max $maxLineBytes): $Path"
                }
            }
        }
        $lineStart = $index + 1
        ++$lineNumber
    }
    return ,$bytes
}

function Get-PartitionNumber {
    param([string]$Value)
    if ($Value -match '^0[xX]([0-9a-fA-F]+)$') {
        return [Convert]::ToInt64($Matches[1], 16)
    }
    if ($Value -match '^[0-9]+$') { return [long]::Parse($Value) }
    throw "Unsupported partition number: $Value"
}

if (-not (Get-Command python -ErrorAction SilentlyContinue)) {
    throw 'Python is required. Install dependencies with: python -m pip install -r requirements-script-upload.txt'
}

$sourceBytes = Assert-ScriptBytes $sourcePath
Write-Host "Checked $ScriptFile ($($sourceBytes.Length) bytes) for $Transport."
if (-not (Test-Path -LiteralPath $scriptsDir -PathType Container)) {
    throw "Missing scripts directory: $scriptsDir"
}
$scriptFiles = @(Get-ChildItem -LiteralPath $scriptsDir -File)
if ($scriptFiles.Count + [int](-not (Test-Path -LiteralPath $targetPath -PathType Leaf)) -gt 16) {
    throw 'The scripts directory must contain 1-16 files.'
}
foreach ($file in $scriptFiles) {
    if ($file.Name -cnotmatch '^[a-zA-Z0-9_.-]{1,43}\.txt$') {
        throw "Unsupported script filename: $($file.Name)"
    }
    if ($file.FullName -ne $targetPath) { $null = Assert-ScriptBytes $file.FullName }
}
if ($ValidateOnly) { return }
if ([System.IO.Path]::GetFullPath($sourcePath) -ne [System.IO.Path]::GetFullPath($targetPath)) {
    [System.IO.File]::WriteAllBytes($targetPath, $sourceBytes)
}

$partitionLine = @(Get-Content -LiteralPath (Join-Path $repoRoot 'firmware/partitions.csv') |
    Where-Object { $_ -match '^\s*scripts\s*,' })
if ($partitionLine.Count -ne 1) { throw 'Expected one scripts partition in firmware/partitions.csv.' }
$fields = @($partitionLine[0] -split ',' | ForEach-Object { $_.Trim() })
if ($fields[1] -ne 'data' -or $fields[2] -ne 'littlefs') {
    throw 'The scripts partition must be data/littlefs.'
}
$offset = Get-PartitionNumber $fields[3]
$size = Get-PartitionNumber $fields[4]
if ($offset -le 0 -or $offset % 4096 -ne 0 -or $size -le 0 -or $size % 4096 -ne 0) {
    throw 'The scripts partition offset and size must be positive and 4096-byte aligned.'
}

& python -c 'import littlefs, esptool' 2>$null
if ($LASTEXITCODE -ne 0) {
    throw 'Missing dependencies. Run: python -m pip install -r requirements-script-upload.txt'
}

$outputDir = Join-Path $repoRoot 'build/script-upload'
New-Item -ItemType Directory -Force -Path $outputDir | Out-Null
$stageDir = Join-Path $outputDir 'content'
New-Item -ItemType Directory -Force -Path $stageDir | Out-Null
Get-ChildItem -LiteralPath $stageDir -File | Remove-Item -Force
Get-ChildItem -LiteralPath $scriptsDir -File | Copy-Item -Destination $stageDir
$imagePath = Join-Path $outputDir 'scripts.bin'
Invoke-Checked 'python' @('-m', 'littlefs', 'create', '--name-max', '64',
    '--block-size', '4096', '--fs-size', [string]$size, $stageDir, $imagePath)
if ((Get-Item -LiteralPath $imagePath).Length -ne $size) {
    throw 'LittleFS image size does not match the scripts partition.'
}
Invoke-Checked 'python' @('-m', 'littlefs', 'list', '--name-max', '64',
    '--block-size', '4096', $imagePath)
Write-Host "Script image ready: $imagePath ($size bytes). Firmware was not built."
if ($GenerateOnly) { return }

if ([System.IO.Ports.SerialPort]::GetPortNames() -notcontains $Port) {
    throw "$Port is not connected. Plug the board's COM socket in and check its port number."
}
$flashOffset = '0x{0:X}' -f $offset
Invoke-Checked 'python' @('-m', 'esptool', '--chip', 'esp32s3', '--port', $Port, 'chip-id')
Invoke-Checked 'python' @('-m', 'esptool', '--chip', 'esp32s3', '--port', $Port,
    'write-flash', $flashOffset, $imagePath)
Write-Host "Updated only the scripts partition at $flashOffset. Connect native USB and click GPIO 4 to run $targetName."
