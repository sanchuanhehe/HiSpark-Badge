# Cross-platform tests for the generated installer. Only use temporary build fixtures.
$ErrorActionPreference = 'Stop'
$script = Join-Path $PSScriptRoot 'public/install.ps1'
$tokens = $errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile($script,[ref]$tokens,[ref]$errors)
if ($errors) { throw ($errors -join [Environment]::NewLine) }
$rootAst = $ast.Find({
    param($node)
    $node -is [System.Management.Automation.Language.AssignmentStatementAst] -and $node.Left.Extent.Text -eq '$root'
}, $true)
$chooseRoot = [ScriptBlock]::Create($rootAst.Right.Extent.Text)
$oldHome = $env:PH3_HOME
try {
    $env:PH3_HOME = $null
    if ((& $chooseRoot) -cne 'D:\PH3') { throw 'Expected default D drive' }
    $env:PH3_HOME = 'E:\Class'
    if ((& $chooseRoot) -cne 'E:\Class') { throw 'Custom PH3_HOME ignored' }
} finally { $env:PH3_HOME = $oldHome }
$functionAst = $ast.Find({
    param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Add-Ph3Path'
}, $true)
. ([ScriptBlock]::Create($functionAst.Extent.Text))
$resolveAst = $ast.Find({
    param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Resolve-Ph3Cli'
}, $true)
. ([ScriptBlock]::Create($resolveAst.Extent.Text))
& {
    $cli = 'D:\PH3\ph3-cli\fbb.cmd'
    $other = 'C:\Users\student\.local\bin\fbb.exe'
    function Get-Command {
        [CmdletBinding()]
        param([string]$Name, [switch]$All)
        if ($Name -ne 'fbb') { throw "Unexpected command lookup: $Name" }
        foreach ($file in $candidates) {
            [pscustomobject]@{ CommandType='Application'; Path=$file; Source=$file }
        }
    }
    foreach ($case in @(
        @{Paths=@($cli); Conflict=$false},
        @{Paths=@($cli,$other); Conflict=$false},
        @{Paths=@($cli,'C:\Users\student\PH3\ph3-cli\fbb.cmd',$other); Conflict=$false},
        @{Paths=@($other,$cli); Conflict=$true}
    )) {
        $candidates = $case.Paths
        $messages = @(Resolve-Ph3Cli $cli 3>&1)
        $warnings = @($messages | Where-Object { $_ -is [System.Management.Automation.WarningRecord] })
        $paths = @($messages | Where-Object { $_ -is [string] })
        if ($paths.Count -ne 1 -or $paths[0] -cne $cli -or [bool]$warnings.Count -ne $case.Conflict) {
            throw "FBB precedence regression: $candidates"
        }
    }
}
$moveAst = $ast.Find({
    param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Move-Ph3BuildState'
}, $true)
. ([ScriptBlock]::Create($moveAst.Extent.Text))
$temp = Join-Path ([IO.Path]::GetTempPath()) ('ph3-test-' + [guid]::NewGuid().ToString('N'))
$project = Join-Path $temp 'badge-workshop'
try {
    [void][IO.Directory]::CreateDirectory($project)
    & {
        foreach ($name in 'IsValid','Run','Update-Ph3BuildFile') {
            $fn = $ast.Find({
                param($node)
                $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name
            }, $true)
            . ([ScriptBlock]::Create($fn.Extent.Text))
        }
        $root = $temp
        $tar = (Get-Command tar -CommandType Application | Select-Object -First 1).Path
        $cache = Join-Path $temp 'fixtures'
        $file = Join-Path $cache 'badge-workshop/main/CMakeLists.txt'
        [void][IO.Directory]::CreateDirectory((Split-Path -Parent $file))
        [IO.File]::WriteAllText($file,'new')
        $after = (Get-FileHash $file).Hash
        # Use a tar fixture, as GNU tar on Linux cannot unpack a real ZIP.
        Run $tar @('-cf',"$cache/badge-workshop.zip",'-C',$cache,'badge-workshop')
        $target = Join-Path $project 'main/CMakeLists.txt'
        [void][IO.Directory]::CreateDirectory((Split-Path -Parent $target))
        [IO.File]::WriteAllText($target,'old')
        $before = (Get-FileHash $target).Hash
        foreach ($attempt in 1,2) {
            Update-Ph3BuildFile 'badge-workshop/main/CMakeLists.txt' $before $after 'marker'
            if (!(IsValid $target $after)) { throw 'Expected updated build file' }
        }
        [IO.File]::WriteAllText($target,'user edits')
        try {
            Update-Ph3BuildFile 'badge-workshop/main/CMakeLists.txt' $before $after 'marker'
            throw 'Expected manual merge'
        } catch { if ($_.Exception.Message -notlike 'Local changes preserved*') { throw } }
        if ([IO.File]::ReadAllText($target) -cne 'user edits') { throw 'User edits overwritten' }
        [IO.Directory]::Delete((Split-Path -Parent $target),$true)
    }
    Move-Ph3BuildState $project
    if (Get-ChildItem -LiteralPath $project -Force) { throw 'Clean install created artifacts' }
    $saved = @('main/card.json','drivers/epd.c','build/sdk/private.pem','.fbb/user.json')
    $generated = @('output/ws53/acore/ws53_liteos_app/CMakeCache.txt','output/build.ninja','.fbb/state/old','.fbb/generated/old','interim_binary/fw')
    foreach ($item in $saved + $generated) {
        $path = Join-Path $project $item
        [void][IO.Directory]::CreateDirectory((Split-Path -Parent $path))
        [IO.File]::WriteAllText($path,"Z:/3602c850a69e Y:/badge-workshop $item")
    }
    Move-Ph3BuildState $project
    Move-Ph3BuildState $project
    $backups = @(Get-ChildItem -LiteralPath $temp -Directory -Filter 'old-*')
    if ($backups.Count -ne 1) { throw 'Expected exactly one backup after two upgrades' }
    foreach ($item in $saved + $generated) {
        $base = $project
        if ($item -in $generated) {
            if (Test-Path -LiteralPath (Join-Path $project $item)) { throw "Stale build: $item" }
            $base = $backups[0].FullName
        }
        if ([IO.File]::ReadAllText((Join-Path $base $item)) -cne "Z:/3602c850a69e Y:/badge-workshop $item") {
            throw "Lost file: $item"
        }
    }
} finally {
    if (Test-Path -LiteralPath $temp) { [IO.Directory]::Delete($temp,$true) }
}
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
foreach ($file in @('ph3.cmd','ph3-env.cmd','fbb.cmd','check_ninja.py')) {
    $source = [IO.File]::ReadAllText((Join-Path $PSScriptRoot $file)).TrimEnd().Replace(([string][char]13), '')
    if (!$ast.Extent.Text.Replace(([string][char]13), '').Contains($source)) { throw "Missing $file in install.ps1" }
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead((Join-Path $PSScriptRoot 'public/PH3-Windows-x64.zip'))
try {
    $sourceEntry = $zip.GetEntry('badge-workshop.zip')
    $stream = $sourceEntry.Open()
    try {
        $package = [IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Read)
        try {
            if (!$package.GetEntry('badge-workshop/main/card.json')) { throw 'Missing source' }
            foreach ($file in $package.Entries) {
                if ($file.FullName -match '/(build|output|\.fbb|CMakeFiles|__pycache__)/|CMakeCache\.txt|build\.ninja|\.pem$') {
                    throw "Unexpected build artifacts: $file"
                }
            }
        } finally { $package.Dispose() }
    } finally { $stream.Dispose() }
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
Write-Host 'PowerShell syntax, FBB precedence, PATH, upgrade, clean sources, CLI templates and offline installer OK'
