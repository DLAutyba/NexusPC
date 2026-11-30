[CmdletBinding()]
param(
    [ValidateSet('auto', 'msvc', 'mingw')]
    [string]$Toolchain = 'auto',
    [switch]$Development,
    [switch]$NoInstaller,
    [switch]$Clean,
    [switch]$NoBootstrap
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $ProjectRoot
. (Join-Path $PSScriptRoot 'toolchain.ps1')

function Invoke-CMakeStep {
    param(
        [Parameter(Mandatory = $true)][string]$CMakePath,
        [Parameter(Mandatory = $true)][string[]]$Arguments,
        [Parameter(Mandatory = $true)][string]$Step
    )
    Write-Host "`n>>> $Step" -ForegroundColor Cyan
    & $CMakePath @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Step failed (exit code $LASTEXITCODE)." }
}

try {
    if (-not $env:OS -or $env:OS -ne 'Windows_NT') {
        throw 'This build script must be run on Windows 10/11 x64.'
    }

    if ($Development) {
        Write-Host '=== NexusPC ZCode: isolated DEVELOPMENT build ===' -ForegroundColor Yellow
    } else {
        Write-Host '=== NexusPC ZCode: Windows x64 PRODUCTION build ===' -ForegroundColor Green
    }

    $vsInstall = $null
    $mingw = $null
    if ($Toolchain -in @('auto', 'msvc')) { $vsInstall = Find-NexusVisualStudio2022 }
    if ($Toolchain -eq 'mingw' -or ($Toolchain -eq 'auto' -and -not $vsInstall)) {
        $mingw = Resolve-NexusMinGW -NoBootstrap:$NoBootstrap
    }

    if ($Toolchain -eq 'auto') {
        if ($vsInstall) { $SelectedToolchain = 'msvc' }
        elseif ($mingw) { $SelectedToolchain = 'mingw' }
        else { throw 'No supported C++ compiler is available. Install Visual Studio C++ or choose portable MinGW.' }
    } else {
        $SelectedToolchain = $Toolchain
    }

    $cmake = Get-NexusApplication 'cmake.exe'
    if (-not $cmake -and $mingw) {
        $candidateCmake = Join-Path $mingw.BinDir 'cmake.exe'
        if (Test-Path -LiteralPath $candidateCmake) { $cmake = $candidateCmake }
    }
    if (-not $cmake) {
        throw 'CMake was not found. Install it with: winget install --id Kitware.CMake -e. Then close and reopen the terminal.'
    }
    $cmakeVersion = & $cmake --version
    if ($LASTEXITCODE -ne 0) { throw 'CMake exists but could not be started.' }
    Write-Host "CMake: $($cmakeVersion | Select-Object -First 1)"

    $buildKind = if ($Development) { 'test' } else { 'release' }
    if ($SelectedToolchain -eq 'msvc') {
        if (-not $vsInstall) { throw 'Visual Studio 2022 C++ Build Tools were not detected.' }
        $buildDir = "build-$buildKind-msvc"
        $configureArgs = @(
            '-S', 'nexus-pc-control',
            '-B', $buildDir,
            '-G', 'Visual Studio 17 2022', '-A', 'x64',
            '-DNEXUS_BUILD_TEST_TOOLS=' + $(if ($Development) { 'ON' } else { 'OFF' }),
            '-DNEXUS_ENABLE_TEST_CLI=' + $(if ($Development) { 'ON' } else { 'OFF' })
        )
        Write-Host "Selected toolchain: Visual Studio 2022 / MSVC ($buildKind)" -ForegroundColor Green
        Write-Host "Visual Studio: $vsInstall"
    } else {
        if (-not $mingw) { throw 'MinGW-w64 could not be initialized.' }
        $env:Path = "$($mingw.BinDir);$env:Path"
        if ($mingw.Ninja) {
            $generator = 'Ninja'
            $makeProgram = $mingw.Ninja
            $buildDir = "build-$buildKind-mingw-ninja"
        } else {
            $generator = 'MinGW Makefiles'
            $makeProgram = $mingw.Make
            $buildDir = "build-$buildKind-mingw-make"
        }
        # Do not pass native backslash paths to CMake. It stores compiler paths
        # in generated .cmake files, where sequences such as \U in C:\Users
        # are interpreted as invalid CMake escapes. Forward slashes are valid
        # on Windows and also handle paths containing spaces as one argument.
        $makeProgramCMake = ConvertTo-NexusCMakePath -Path $makeProgram
        $cxxCompilerCMake = ConvertTo-NexusCMakePath -Path $mingw.Cxx
        $rcCompilerCMake = ConvertTo-NexusCMakePath -Path $mingw.Windres
        $configureArgs = @(
            '-S', 'nexus-pc-control',
            '-B', $buildDir,
            '-G', $generator,
            '-DCMAKE_BUILD_TYPE=Release',
            "-DCMAKE_MAKE_PROGRAM:FILEPATH=$makeProgramCMake",
            "-DCMAKE_CXX_COMPILER:FILEPATH=$cxxCompilerCMake",
            "-DCMAKE_RC_COMPILER:FILEPATH=$rcCompilerCMake",
            '-DNEXUS_BUILD_TEST_TOOLS=' + $(if ($Development) { 'ON' } else { 'OFF' }),
            '-DNEXUS_ENABLE_TEST_CLI=' + $(if ($Development) { 'ON' } else { 'OFF' })
        )
        Write-Host "Selected toolchain: MinGW-w64 ($($mingw.Target)) / $generator ($buildKind)" -ForegroundColor Green
        Write-Host "Toolchain source: $($mingw.Origin)"
    }

    if ($SelectedToolchain -eq 'mingw' -and -not $Clean) {
        $cacheFile = Join-Path $buildDir 'CMakeCache.txt'
        if (Test-Path -LiteralPath $cacheFile) {
            $cachedRcLine = Get-Content -LiteralPath $cacheFile | Where-Object { $_ -match '^CMAKE_RC_COMPILER:[^=]+=' } | Select-Object -First 1
            if ($cachedRcLine) {
                $cachedRcPath = ($cachedRcLine -replace '^CMAKE_RC_COMPILER:[^=]+=', '').Trim()
                if ($cachedRcPath -ine $rcCompilerCMake) {
                    Write-Host 'Removing stale CMake cache with an old/incompatible RC compiler path...' -ForegroundColor Yellow
                    Remove-Item -LiteralPath $buildDir -Recurse -Force
                }
            }
        }
    }

    if ($Clean -and (Test-Path -LiteralPath $buildDir)) {
        Write-Host "Removing previous build directory: $buildDir"
        Remove-Item -LiteralPath $buildDir -Recurse -Force
    }

    Invoke-CMakeStep -CMakePath $cmake -Arguments $configureArgs -Step 'Configure CMake'
    Invoke-CMakeStep -CMakePath $cmake -Arguments @('--build', $buildDir, '--config', 'Release', '--parallel') -Step 'Compile application'

    $exePath = Join-Path $buildDir 'bin\NexusPCControl.exe'
    if (-not (Test-Path -LiteralPath $exePath)) {
        throw "Build returned success, but the expected executable was not found: $exePath"
    }

    if ($Development) {
        $mockPath = Join-Path $buildDir 'bin\mocktg.exe'
        if (-not (Test-Path -LiteralPath $mockPath)) {
            throw "Development build returned success, but mock Telegram server was not found: $mockPath"
        }

        # Keep the E2E scripts' long-standing default path stable regardless of
        # whether this CMake tree was generated by MSVC, Ninja, or MinGW Make.
        $testStageBin = Join-Path $ProjectRoot 'build-test\bin'
        New-Item -ItemType Directory -Force -Path $testStageBin | Out-Null
        foreach ($testFile in @('NexusPCControl.exe', 'mocktg.exe')) {
            $staleTestFile = Join-Path $testStageBin $testFile
            if (Test-Path -LiteralPath $staleTestFile) { Remove-Item -LiteralPath $staleTestFile -Force }
        }
        Copy-Item -LiteralPath $exePath -Destination (Join-Path $testStageBin 'NexusPCControl.exe') -Force
        Copy-Item -LiteralPath $mockPath -Destination (Join-Path $testStageBin 'mocktg.exe') -Force

        Write-Host "`nDEVELOPMENT BUILD OK ($SelectedToolchain)" -ForegroundColor Green
        Write-Host "  Application: $exePath"
        Write-Host "  Mock server: $mockPath"
        Write-Host "  E2E staging: $testStageBin"
        Write-Host 'This build contains test-only CLI hooks. Never distribute it.' -ForegroundColor Yellow
        exit 0
    }

    $distDir = Join-Path $ProjectRoot 'dist'
    New-Item -ItemType Directory -Force -Path $distDir | Out-Null
    foreach ($staleFile in @('NexusPCControl.exe', 'NexusPCControl_Setup.exe')) {
        $stalePath = Join-Path $distDir $staleFile
        if (Test-Path -LiteralPath $stalePath) { Remove-Item -LiteralPath $stalePath -Force }
    }
    $stagedExe = Join-Path $distDir 'NexusPCControl.exe'
    Copy-Item -LiteralPath $exePath -Destination $stagedExe -Force
    Write-Host "Executable created: $stagedExe" -ForegroundColor Green

    if ($NoInstaller) {
        Write-Host 'Installer skipped because -NoInstaller was specified.' -ForegroundColor Yellow
        exit 0
    }

    $iscc = Find-NexusInnoCompiler
    if (-not $iscc) {
        Write-Host 'Inno Setup 6/7 was not found. The EXE is ready; the installer step was skipped.' -ForegroundColor Yellow
        Write-Host 'Set INNO_SETUP_PATH to the Inno Setup folder or ISCC.exe, then run build.bat again.'
        exit 0
    }

    Write-Host "`n>>> Build installer with: $iscc" -ForegroundColor Cyan
    & $iscc 'installer\NexusPCControl.iss'
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed (exit code $LASTEXITCODE)." }
    $setupPath = Join-Path $distDir 'NexusPCControl_Setup.exe'
    if (-not (Test-Path -LiteralPath $setupPath)) { throw "Inno Setup reported success, but installer was not found: $setupPath" }

    Write-Host "`nBUILD OK ($SelectedToolchain)" -ForegroundColor Green
    Write-Host "  $stagedExe"
    Write-Host "  $setupPath"
    exit 0
}
catch {
    Write-Host "`nBUILD FAILED: $($_.Exception.Message)" -ForegroundColor Red
    if ($Development) {
        Write-Host 'This is a test-only build. Do not distribute its executable.' -ForegroundColor Yellow
    } else {
        Write-Host 'Production CMake flags keep all test-only CLI hooks and mock tools disabled.' -ForegroundColor Yellow
    }
    exit 1
}
