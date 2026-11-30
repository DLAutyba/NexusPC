# Shared NexusPC Windows toolchain discovery/bootstrap helper.
# Downloads a pinned WinLibs x64 UCRT/SEH GCC archive into LocalAppData only.

$script:NexusWinLibsUrl = 'https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-14.0.0-ucrt-r1/winlibs-x86_64-posix-seh-gcc-16.2.0-mingw-w64ucrt-14.0.0-r1.7z'
$script:NexusWinLibsSha256 = '9714f9e55905000ec2a066ae033abdfe8c93083a925e3fe015d3c7cc4bb1c918'
$script:NexusWinLibsArchiveName = 'winlibs-x86_64-posix-seh-gcc-16.2.0-mingw-w64ucrt-14.0.0-r1.7z'

function ConvertTo-NexusCMakePath {
    param([Parameter(Mandatory = $true)][string]$Path)
    # CMake writes compiler paths into generated .cmake files. Native Windows
    # backslashes such as C:\Users\... can be parsed as invalid CMake escapes
    # (for example, \U). Forward-slash paths are accepted by Windows tools.
    $absolutePath = [System.IO.Path]::GetFullPath($Path)
    return ($absolutePath -replace '\\', '/')
}

function Get-NexusApplication {
    param([Parameter(Mandatory = $true)][string]$Name)
    $command = Get-Command $Name -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandType -eq 'Application' } |
        Select-Object -First 1
    if ($command) { return [string]$command.Source }
    return $null
}

function Find-NexusVisualStudio2022 {
    $candidates = @()
    if (${env:ProgramFiles(x86)}) {
        $candidates += Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    }
    if ($env:ProgramFiles) {
        $candidates += Join-Path $env:ProgramFiles 'Microsoft Visual Studio\Installer\vswhere.exe'
    }
    $vswhere = $candidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    if (-not $vswhere) { return $null }

    $installationPath = & $vswhere -version '[17.0,18.0)' -latest -products '*' `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null |
        Select-Object -First 1
    if ($LASTEXITCODE -eq 0 -and $installationPath -and
        (Test-Path -LiteralPath (Join-Path $installationPath 'VC\Tools\MSVC'))) {
        return [string]$installationPath
    }
    return $null
}

function Find-NexusSevenZip {
    $fromPath = Get-NexusApplication '7z.exe'
    if ($fromPath) { return $fromPath }
    $candidates = @()
    if ($env:ProgramFiles) { $candidates += Join-Path $env:ProgramFiles '7-Zip\7z.exe' }
    if (${env:ProgramFiles(x86)}) { $candidates += Join-Path ${env:ProgramFiles(x86)} '7-Zip\7z.exe' }
    return ($candidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1)
}

function New-NexusMinGWInfo {
    param(
        [Parameter(Mandatory = $true)][string]$BinDirectory,
        [Parameter(Mandatory = $true)][string]$Origin
    )
    $gxx = Join-Path $BinDirectory 'g++.exe'
    $windres = Join-Path $BinDirectory 'windres.exe'
    if (-not (Test-Path -LiteralPath $gxx) -or -not (Test-Path -LiteralPath $windres)) { return $null }

    $targetOutput = & $gxx -dumpmachine 2>$null
    if ($LASTEXITCODE -ne 0) { return $null }
    $target = [string]($targetOutput | Select-Object -First 1)
    if ($target -notmatch '^x86_64.*(mingw|windows-gnu)') { return $null }

    $ninja = Join-Path $BinDirectory 'ninja.exe'
    $make = Join-Path $BinDirectory 'mingw32-make.exe'
    if (-not (Test-Path -LiteralPath $ninja)) { $ninja = Get-NexusApplication 'ninja.exe' }
    if (-not (Test-Path -LiteralPath $make)) { $make = Get-NexusApplication 'mingw32-make.exe' }
    if (-not $ninja -and -not $make) { return $null }

    return [PSCustomObject]@{
        Cxx = $gxx
        Windres = $windres
        Ninja = $(if ($ninja -and (Test-Path -LiteralPath $ninja)) { $ninja } else { $null })
        Make = $(if ($make -and (Test-Path -LiteralPath $make)) { $make } else { $null })
        Target = $target
        BinDir = $BinDirectory
        Origin = $Origin
    }
}

function Find-NexusMinGW {
    $directories = @()
    foreach ($entry in ($env:Path -split ';')) {
        $clean = $entry.Trim().Trim('"')
        if ($clean -and (Test-Path -LiteralPath $clean)) { $directories += $clean }
    }
    $directories += @(
        (Join-Path $env:LOCALAPPDATA 'NexusPC\toolchains\winlibs-16.2.0-ucrt-posix\mingw64\bin'),
        'C:\msys64\ucrt64\bin',
        'C:\msys64\mingw64\bin',
        'C:\mingw64\bin',
        'C:\mingw\bin'
    )

    $unique = @{}
    foreach ($directory in $directories) {
        if (-not $directory -or $unique.ContainsKey($directory.ToLowerInvariant())) { continue }
        $unique[$directory.ToLowerInvariant()] = $true
        $info = New-NexusMinGWInfo -BinDirectory $directory -Origin 'existing installation'
        if ($info) { return $info }
    }
    return $null
}

function Install-NexusPortableMinGW {
    param([switch]$NoPrompt)

    $cacheRoot = Join-Path $env:LOCALAPPDATA 'NexusPC\toolchains'
    $toolRoot = Join-Path $cacheRoot 'winlibs-16.2.0-ucrt-posix'
    $archivePath = Join-Path $cacheRoot $script:NexusWinLibsArchiveName

    $cachedGxx = Join-Path $toolRoot 'mingw64\bin\g++.exe'
    if (Test-Path -LiteralPath $cachedGxx) {
        $cachedInfo = New-NexusMinGWInfo -BinDirectory (Split-Path -Parent $cachedGxx) -Origin 'portable WinLibs cache'
        if ($cachedInfo) {
            if (Test-Path -LiteralPath $archivePath) { Remove-Item -LiteralPath $archivePath -Force -ErrorAction SilentlyContinue }
            return $cachedInfo
        }
    }

    $sevenZip = Find-NexusSevenZip
    if (-not $sevenZip) {
        throw @'
Portable compiler extraction needs 7-Zip (a small utility, not Visual Studio).
Install it from https://www.7-zip.org/ or run:
  winget install --id 7zip.7zip -e
Then start build.bat again.
'@
    }

    if (-not (Test-Path -LiteralPath $env:LOCALAPPDATA)) {
        throw 'LOCALAPPDATA is not available; cannot create the per-user portable toolchain cache.'
    }
    New-Item -ItemType Directory -Force -Path $cacheRoot | Out-Null

    if (-not (Test-Path -LiteralPath (Join-Path $toolRoot 'mingw64\bin\g++.exe'))) {
        if (Test-Path -LiteralPath $archivePath) {
            $existingHash = (Get-FileHash -LiteralPath $archivePath -Algorithm SHA256).Hash.ToLowerInvariant()
            if ($existingHash -ne $script:NexusWinLibsSha256) {
                Write-Host 'Cached MinGW archive has an unexpected checksum; downloading a clean copy.' -ForegroundColor Yellow
                Remove-Item -LiteralPath $archivePath -Force
            }
        }

        if (-not (Test-Path -LiteralPath $archivePath)) {
            if (-not $NoPrompt) {
                Write-Host ''
                Write-Host 'A portable MinGW-w64 compiler is not installed.' -ForegroundColor Yellow
                Write-Host 'The build will download a verified archive of about 105 MB once.'
                Write-Host 'It will be stored under %LOCALAPPDATA%\NexusPC\toolchains.'
                $answer = Read-Host 'Download it now? [Y/N]'
                if ($answer -notmatch '^(Y|YES|Д|ДА)$') { return $null }
            }

            Write-Host 'Downloading portable MinGW-w64 (about 105 MB)...' -ForegroundColor Cyan
            $oldProgressPreference = $ProgressPreference
            $ProgressPreference = 'SilentlyContinue'
            try {
                try { [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12 } catch {}
                Invoke-WebRequest -Uri $script:NexusWinLibsUrl -OutFile $archivePath -UseBasicParsing -TimeoutSec 1200
            }
            finally { $ProgressPreference = $oldProgressPreference }
        }

        $downloadHash = (Get-FileHash -LiteralPath $archivePath -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($downloadHash -ne $script:NexusWinLibsSha256) {
            Remove-Item -LiteralPath $archivePath -Force -ErrorAction SilentlyContinue
            throw "MinGW archive checksum mismatch. Expected $($script:NexusWinLibsSha256), got $downloadHash. The archive was deleted."
        }

        if (Test-Path -LiteralPath $toolRoot) { Remove-Item -LiteralPath $toolRoot -Recurse -Force }
        New-Item -ItemType Directory -Force -Path $toolRoot | Out-Null
        Write-Host 'Extracting portable compiler...' -ForegroundColor Cyan
        & $sevenZip x '-y' "-o$toolRoot" $archivePath
        if ($LASTEXITCODE -ne 0) { throw "7-Zip extraction failed with exit code $LASTEXITCODE." }
    }

    $gxxFile = Get-ChildItem -LiteralPath $toolRoot -Filter 'g++.exe' -File -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match '\\mingw64\\bin\\g\+\+\.exe$' } |
        Select-Object -First 1
    if (-not $gxxFile) {
        throw "The downloaded archive was extracted, but mingw64\bin\g++.exe was not found under $toolRoot."
    }

    $binDirectory = $gxxFile.DirectoryName
    $info = New-NexusMinGWInfo -BinDirectory $binDirectory -Origin 'portable WinLibs cache'
    if (-not $info) {
        throw "Portable MinGW was extracted to $binDirectory, but GCC, windres, or Ninja/Make validation failed."
    }
    # Keep only the unpacked toolchain. The 105 MB download is no longer needed.
    Remove-Item -LiteralPath $archivePath -Force -ErrorAction SilentlyContinue
    return $info
}

function Resolve-NexusMinGW {
    param([switch]$NoBootstrap)
    $info = Find-NexusMinGW
    if ($info) { return $info }
    if ($NoBootstrap) {
        throw 'No working MinGW-w64 toolchain was found and -NoBootstrap was specified.'
    }
    $installed = Install-NexusPortableMinGW
    if (-not $installed) { throw 'Portable MinGW download was cancelled. Run build.bat again and answer Y to download the compiler.' }
    return $installed
}

function Find-NexusInnoCompiler {
    $fromPath = Get-NexusApplication 'ISCC.exe'
    if ($fromPath) { return $fromPath }

    $candidates = @()

    # Allow an explicit path to either ISCC.exe or its installation directory.
    if ($env:INNO_SETUP_PATH) {
        if ([System.IO.Path]::GetExtension($env:INNO_SETUP_PATH) -ieq '.exe') {
            $candidates += $env:INNO_SETUP_PATH
        } else {
            $candidates += Join-Path $env:INNO_SETUP_PATH 'ISCC.exe'
        }
    }

    # Inno Setup's default non-admin install is per-user under LocalAppData.
    if ($env:LOCALAPPDATA) {
        $candidates += Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 7\ISCC.exe'
        $candidates += Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 6\ISCC.exe'
    }
    if (${env:ProgramFiles(x86)}) {
        $candidates += Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 7\ISCC.exe'
        $candidates += Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe'
    }
    if ($env:ProgramFiles) {
        $candidates += Join-Path $env:ProgramFiles 'Inno Setup 7\ISCC.exe'
        $candidates += Join-Path $env:ProgramFiles 'Inno Setup 6\ISCC.exe'
    }

    # Also read the actual registered installation path for custom locations.
    $uninstallKeys = @(
        'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*',
        'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*',
        'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*'
    )
    $installedEntries = Get-ItemProperty -Path $uninstallKeys -ErrorAction SilentlyContinue
    foreach ($entry in $installedEntries) {
        if ($entry.DisplayName -like 'Inno Setup*' -and $entry.InstallLocation) {
            $candidates += Join-Path ([string]$entry.InstallLocation) 'ISCC.exe'
        }
    }

    return ($candidates |
        Where-Object { $_ -and (Test-Path -LiteralPath $_ -PathType Leaf) } |
        Select-Object -First 1)
}
