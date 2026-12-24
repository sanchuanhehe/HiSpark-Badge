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
    $hash = '2487706a448da0be99218566cb8e241d5e55a84a496fe3f1aa00df3b3b7331a5'
    if (Test-Path -LiteralPath $project) {
        if (((Get-Item -LiteralPath $project -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            !(Test-Path -LiteralPath $entry -PathType Leaf) -or !(Test-Path -LiteralPath $marker -PathType Leaf) -or
            ([IO.File]::ReadAllText($marker).Trim() -ne $version)) {
            throw "Keeping existing $project untouched. Choose another PH3_HOME."
        }
        Write-Host 'Reusing this version. Your card and local changes are preserved.'
    } else {
        $stage = Join-Path $baseDir ('.ph3.' + [guid]::NewGuid().ToString('N'))
        [void][IO.Directory]::CreateDirectory($stage)
        try {
            $zip = Join-Path $stage 'badge-workshop.zip'
            $verified = $false
            foreach ($site in 'gitcode.com','github.com') {
                $uri = "https://$site/sanchuanhehe/HiSpark-Badge/releases/download/$version/badge-workshop.zip"
                Write-Host "Downloading from $site"
                try {
                    Invoke-WebRequest -UseBasicParsing -Uri $uri -OutFile $zip -TimeoutSec 120
                    if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $hash) {
                        throw 'SHA-256 mismatch'
                    }
                    $verified = $true
                    break
                } catch { Write-Warning $_.Exception.Message }
            }
            if (!$verified) { throw 'Could not verify the workshop download.' }
            Expand-Archive -LiteralPath $zip -DestinationPath $stage
            $src = Join-Path $stage 'badge-workshop'
            if (!(Test-Path -LiteralPath (Join-Path $src 'setup.cmd') -PathType Leaf)) {
                throw 'Missing setup.cmd'
            }
            [IO.File]::WriteAllText((Join-Path $src '.ph3-version'), $version)
            [IO.Directory]::Move($src, $project)
        } finally {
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
