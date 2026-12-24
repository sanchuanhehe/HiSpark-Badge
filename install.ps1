# HiSpark Badge PH3. Keep ASCII for Windows PowerShell 5.1 and irm | iex.
& {
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue'
    $version = 'ph3-setup-1.0.0'
    $mode = if ($env:PH3_MODE) { $env:PH3_MODE } else { 'build' }
    if ($mode -notin @('build','download','flasher','replace-fbb')) {
        throw 'PH3_MODE must be build, download, flasher or replace-fbb.'
    }
    $baseDir = if ($env:PH3_HOME) { $env:PH3_HOME } else { Join-Path $HOME 'HiSpark-PH3' }
    $baseDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($baseDir)
    $project = Join-Path $baseDir 'badge-workshop'
    $entry = Join-Path $project 'setup.cmd'
    $marker = Join-Path $project '.ph3-version'
    $commit = '442e6bc93465eefb7b917ae58051a6cc864ae865'
    $tree = 'b91449af74216679ac43af874db2d2ed7b1cb8fe'
    $revision = "ph3-$commit"
    $git = (Get-Command git -CommandType Application -ErrorAction Stop | Select-Object -First 1).Path
    function Invoke-Ph3Git([string]$dir, [string[]]$options) {
        & $git -C $dir @options
        if ($LASTEXITCODE -ne 0) { throw "Git $($options[0]) failed ($LASTEXITCODE)" }
    }
    $installed = $null
    if (Test-Path -LiteralPath $project) {
        if (Test-Path -LiteralPath $marker -PathType Leaf) { $installed = [IO.File]::ReadAllText($marker).Trim() }
        if (((Get-Item -LiteralPath $project -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            !(Test-Path -LiteralPath $entry -PathType Leaf) -or $installed -notin @($version,$revision,'ph3-2113848dcb7720f5404bc6404d9af03069d61162')) {
            throw "Keeping existing $project untouched. Choose another PH3_HOME."
        }
    }
    if ($installed -eq $revision -and (Test-Path -LiteralPath (Join-Path $project '.git') -PathType Container)) {
        Write-Host 'Reusing the existing workshop repository.'
    } else {
        foreach ($key in 'GIT_DIR','GIT_WORK_TREE','GIT_INDEX_FILE','GIT_COMMON_DIR','GIT_OBJECT_DIRECTORY','GIT_ALTERNATE_OBJECT_DIRECTORIES') {
            if ([Environment]::GetEnvironmentVariable($key)) { throw "Unset $key and retry from a normal terminal." }
        }
        $id = [guid]::NewGuid().ToString('N').Substring(0,8)
        $stage = Join-Path $baseDir ".ph3.$id"
        $repo = Join-Path $stage 'upstream'
        $src = Join-Path $stage 'badge-workshop'
        $backup = Join-Path $baseDir "old-$id"
        $promptBefore = $env:GIT_TERMINAL_PROMPT
        [void](New-Item -ItemType Directory -Path $stage -Force:$false)
        try {
            $env:GIT_TERMINAL_PROMPT = '0'
            [void][IO.Directory]::CreateDirectory($repo)
            Invoke-Ph3Git $repo @('init','-q','--template=')
            Invoke-Ph3Git $repo @('config','core.autocrlf','false')
            $exported = $false
            foreach ($site in 'github.com','gitcode.com') {
                try {
                    Invoke-Ph3Git $repo @('config','remote.origin.url',"https://$site/sanchuanhehe/HiSpark-Badge.git")
                    Invoke-Ph3Git $repo @('fetch','-q','--no-tags','--depth=1','--filter=blob:none','origin',$commit)
                    if ((Invoke-Ph3Git $repo @('rev-parse','FETCH_HEAD')) -ne $commit) { throw 'Unexpected commit' }
                    Invoke-Ph3Git $repo @('read-tree','-m','-u',"$($commit):firmware/badge-workshop")
                    Invoke-Ph3Git $repo @('checkout-index','--all','--force','--prefix=../badge-workshop/')
                    $exported = $true
                    break
                } catch { Write-Warning "$site failed. $($_.Exception.Message)" }
            }
            if (!$exported -or !(Test-Path -LiteralPath (Join-Path $src 'setup.cmd') -PathType Leaf)) {
                throw 'Could not download the workshop source.'
            }
            Invoke-Ph3Git $src @('init','-q','--template=')
            Invoke-Ph3Git $src @('symbolic-ref','HEAD','refs/heads/main')
            Invoke-Ph3Git $src @('config','core.autocrlf','false')
            Invoke-Ph3Git $src @('add','-f','--','.')
            Invoke-Ph3Git $src @('update-index','--chmod=+x','setup.command')
            if ((Invoke-Ph3Git $src @('write-tree')) -ne $tree) { throw 'Workshop Git tree mismatch' }
            Invoke-Ph3Git $src @('-c','user.name=PH3 Workshop','-c','user.email=workshop@ph3.invalid',
                '-c','core.hooksPath=.git/hooks','commit','--no-gpg-sign','-q','-m','Initial PH3 workshop (442e6bc)')
            [void][IO.Directory]::CreateDirectory((Join-Path $src '.git/info'))
            [IO.File]::WriteAllText((Join-Path $src '.git/info/exclude'),"/.ph3-version`n")
            [IO.File]::WriteAllText((Join-Path $src '.ph3-version'), $revision)
            if ($installed) {
                [IO.Directory]::Move($project,$backup)
                Write-Host "Previous workshop moved to $backup"
            }
            try { [IO.Directory]::Move($src,$project) }
            catch {
                if ($installed -and !(Test-Path -LiteralPath $project)) { [IO.Directory]::Move($backup,$project) }
                throw
            }
            Write-Host 'Git ready: main, source 442e6bc, no remote'
        } finally {
            $env:GIT_TERMINAL_PROMPT = $promptBefore
            Remove-Item -LiteralPath $stage -Recurse -Force
        }
    }
    Write-Host "Project directory  $project"
    if ($mode -eq 'download') { return }
    $previous = $env:PH3_ONLINE
    try {
        $env:PH3_ONLINE = '1'
        switch ($mode) {
            'flasher' { & $entry --install-flasher }
            'replace-fbb' { & $entry --replace-fbb }
            'build' { & $entry }
        }
        if ($LASTEXITCODE -ne 0) { throw "PH3 setup failed ($LASTEXITCODE). See $project/docs/environment.md" }
    } finally {
        $env:PH3_ONLINE = $previous
    }
}
