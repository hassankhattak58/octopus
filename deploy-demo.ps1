param(
    [ValidatePattern('^COM[0-9]+$')][string]$Port = 'COM3',
    [ValidateSet('USB', 'BLE')][string]$Transport = 'USB',
    [string]$ScriptFile = 'payload.txt',
    [switch]$ValidateOnly,
    [switch]$GenerateOnly
)

& (Join-Path $PSScriptRoot 'tools/deploy-demo.ps1') -Port $Port -Transport $Transport `
    -ScriptFile $ScriptFile -ValidateOnly:$ValidateOnly -GenerateOnly:$GenerateOnly
if ($LASTEXITCODE -ne 0 -and $null -ne $LASTEXITCODE) { exit $LASTEXITCODE }
