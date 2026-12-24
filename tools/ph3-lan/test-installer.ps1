# Cross-platform, read-only tests for the generated Windows installer.
$ErrorActionPreference = 'Stop'
$script = Join-Path $PSScriptRoot 'public/install.ps1'
$tokens = $errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile($script,[ref]$tokens,[ref]$errors)
if ($errors) { throw ($errors -join [Environment]::NewLine) }
$functionAst = $ast.Find({
    param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Add-Ph3Path'
}, $true)
. ([ScriptBlock]::Create($functionAst.Extent.Text))
$bin = 'D:\PH3\ph3-cli'
foreach ($case in @(
    @{Before=''; After=$bin},
    @{Before=$bin; After=$bin},
    @{Before="D:\ph3\ph3-cli\;$bin"; After=$bin},
    @{Before='%USERPROFILE%\bin;D:\Programs With Spaces'; After="$bin;%USERPROFILE%\bin;D:\Programs With Spaces"},
    @{Before='A;B;"D:\PH3\ph3-cli";C'; After="$bin;A;B;C"},
    @{Before="D:\PH3\ph3-cli-old;$bin"; After="$bin;D:\PH3\ph3-cli-old"}
)) {
    $pathValue = Add-Ph3Path $case.Before $bin
    if ($pathValue -cne $case.After -or (Add-Ph3Path $pathValue $bin) -cne $case.After) {
        throw "PATH regression: $pathValue"
    }
}
foreach ($file in @('ph3.cmd','ph3-env.cmd','fbb.cmd')) {
    $source = [IO.File]::ReadAllText((Join-Path $PSScriptRoot $file)).TrimEnd().Replace(([string][char]13), '')
    if (!$ast.Extent.Text.Replace(([string][char]13), '').Contains($source)) { throw "Missing $file in install.ps1" }
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead((Join-Path $PSScriptRoot 'public/PH3-Windows-x64.zip'))
try {
    $digest = (Get-FileHash -LiteralPath $script -Algorithm SHA256).Hash
    $stream = $zip.GetEntry('install.ps1').Open()
    try {
        if ((Get-FileHash -InputStream $stream -Algorithm SHA256).Hash -ne $digest) { throw 'Stale offline installer' }
    } finally { $stream.Dispose() }
    $reader = [IO.StreamReader]::new($zip.GetEntry('Install.cmd').Open())
    try {
        if ($reader.ReadToEnd() -notmatch $digest) { throw 'Stale offline launcher' }
    } finally { $reader.Dispose() }
} finally { $zip.Dispose() }
Write-Host 'PowerShell syntax, PATH, CLI templates and offline installer OK'
