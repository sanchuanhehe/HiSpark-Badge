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
$chooseRoot = [ScriptBlock]::Create($ast.ParamBlock.Extent.Text + [Environment]::NewLine + $rootAst.Right.Extent.Text)
$oldHome = $env:PH3_HOME
try {
    $env:PH3_HOME = $null
    if ((& $chooseRoot) -cne 'D:\PH3') { throw 'Expected default D drive' }
    if (($chooseRoot.ToString() | Invoke-Expression) -cne 'D:\PH3') { throw 'Default pipeline failed' }
    $env:PH3_HOME = 'E:\Class'
    if ((& $chooseRoot) -cne 'E:\Class') { throw 'Custom PH3_HOME ignored' }
    foreach ($letter in 'C','c','c:') {
        if ((& $chooseRoot -Drive $letter) -cne 'C:\PH3') { throw 'Explicit drive ignored' }
    }
    if ((& $chooseRoot -Drive D) -cne 'D:\PH3' -or $env:PH3_HOME -cne 'E:\Class') { throw 'Drive selection leaked' }
    foreach ($bad in 'C:\Windows','CD','..','1','C::') {
        try {
            & $chooseRoot -Drive $bad
            throw "Accepted invalid drive: $bad"
        } catch { if ($_.Exception.Message -notlike 'Invalid drive*') { throw } }
    }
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
foreach ($name in 'Run','Initialize-Ph3Root','Install-Ph3Project') {
    $fn = $ast.Find({
        param($node)
        $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name
    }, $true)
    . ([ScriptBlock]::Create($fn.Extent.Text))
}
$temp = Join-Path ([IO.Path]::GetTempPath()) ('ph3-test-' + [guid]::NewGuid().ToString('N'))
$project = Join-Path $temp 'badge-workshop'
$git = (Get-Command git -CommandType Application | Select-Object -First 1).Path
$tar = (Get-Command tar -CommandType Application | Select-Object -First 1).Path
$archive = Join-Path $PSScriptRoot 'public/badge-workshop.zip'
try {
    Initialize-Ph3Root $temp
    $stamp = Join-Path $temp '.ph3-lan'
    $layout = 'ph3-lan-windows-x64-v1'
    if ([IO.File]::ReadAllText($stamp).Trim() -ne $layout) { throw 'Unexpected initial layout' }
    $other = Join-Path $temp 'other'
    [void][IO.Directory]::CreateDirectory($other)
    [IO.File]::WriteAllText((Join-Path $other 'keep.txt'),'keep')
    try { Initialize-Ph3Root $other; throw 'Accepted unmarked folder' }
    catch { if ($_.Exception.Message -notlike 'Existing folder kept intact*') { throw } }
    if (Test-Path (Join-Path $other '.ph3-lan')) { throw 'Unmarked folder modified' }
    foreach ($unknown in 'ffffffffffffffff','ph3-lan-windows-x64-v2','') {
        [IO.File]::WriteAllText($stamp,$unknown)
        try { Initialize-Ph3Root $temp; throw 'Accepted unknown stamp' }
        catch { if ($_.Exception.Message -notlike 'Unrecognized PH3 kit*') { throw } }
        if ([IO.File]::ReadAllText($stamp) -cne $unknown) { throw 'Unknown marker modified' }
    }
    foreach ($legacy in '2573bd172512ddf3','9f9037b7d80a10ee','3319c5ea098bfff6','d558dfb4dc2763a1',
             '0cfeb8aed8d702d8','4766c6774c64ed61','648f97788b688bb6','3c2af184d54b3c10','6cc988f9d7315d55') {
        Set-Content -LiteralPath $stamp -Value $legacy -Encoding ASCII
        Initialize-Ph3Root $temp
        Initialize-Ph3Root $temp
        if ([IO.File]::ReadAllText($stamp).Trim() -ne $layout) { throw "Migration failed: $legacy" }
    }
    Write-Host 'PASS PH3 layout, legacy migrations, rerun, unrelated folders and unknown markers'
    # Linux GNU tar needs a tar fixture. Windows and macOS support ZIP directly.
    if ($IsLinux) {
        Expand-Archive -LiteralPath $archive -DestinationPath "$temp/fixture"
        $archive = "$temp/source.tar"
        Run $tar @('-cf',$archive,'-C',"$temp/fixture",'badge-workshop')
    }
    Install-Ph3Project $temp $archive $git $tar
    if ((& $git -C $project symbolic-ref HEAD) -ne 'refs/heads/main' -or
        (& $git -C $project rev-list --count HEAD) -ne '1' -or
        (& $git -C $project remote) -or (& $git -C $project status --porcelain)) { throw 'Not a clean local main' }
    $tree = & $git -C $project rev-parse 'HEAD^{tree}'
    $card = Join-Path $project 'main/card.json'
    $original = [IO.File]::ReadAllText($card)
    [IO.File]::WriteAllText($card,'class edit')
    if ((& $git -C $project diff --name-only) -ne 'main/card.json') { throw 'Card edits invisible' }
    Run $git @('-C',$project,'-c','user.name=Test','-c','user.email=test@example.invalid','commit','--no-gpg-sign','-qam','Student work')
    [void][IO.Directory]::CreateDirectory("$project/output")
    [IO.File]::WriteAllText("$project/output/CMakeCache.txt",'Y:/old')
    if (& $git -C $project status --porcelain) { throw 'Cache tracked by Git' }
    $bad = Join-Path $temp 'bad.tar'
    Run $tar @('-cf',$bad,'-C',$temp,'badge-workshop/main/card.json')
    try { Install-Ph3Project $temp $bad $git $tar; throw 'Invalid source accepted' }
    catch { if ($_.Exception.Message -notlike 'Unexpected project archive*') { throw } }
    if ([IO.File]::ReadAllText($card) -ne 'class edit') { throw 'Failed install touched project' }
    Set-Content -LiteralPath $stamp -Value '6cc988f9d7315d55' -Encoding ASCII
    Initialize-Ph3Root $temp
    Install-Ph3Project $temp $archive $git $tar
    $backups = @(Get-ChildItem -LiteralPath $temp -Directory -Filter 'old-*')
    if ($backups.Count -ne 1 -or (& $git -C $backups[0].FullName rev-list --count HEAD) -ne '2' -or
        [IO.File]::ReadAllText((Join-Path $backups[0].FullName 'main/card.json')) -ne 'class edit') { throw 'Backup lost work' }
    if ((Test-Path "$project/output") -or [IO.File]::ReadAllText($card) -ne $original -or
        (& $git -C $project rev-parse 'HEAD^{tree}') -ne $tree -or
        (& $git -C $project rev-list --count HEAD) -ne '1') { throw 'Reinstall did not restore baseline' }
    Write-Host "PASS fresh Git main, replacement, backup, bad archive, source tree $tree"
} finally {
    if ([IO.Directory]::Exists($temp)) { Remove-Item -LiteralPath $temp -Recurse -Force }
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
