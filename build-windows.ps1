# Builds this projectM fork for Windows: build\x64\install and build\x86\install (the 32-bit one suits AMPS5).
# Uses the libraries already built by ..\projectM\build.ps1 and build-x86.ps1; run those first on a new PC.
# Needs Visual Studio 2026 with "Desktop development with C++".
param([ValidateSet('x64', 'x86', 'both')][string]$Arch = 'both', [int]$Jobs = 6)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot -replace '\\', '/'
$libs = (Resolve-Path "$PSScriptRoot\..\projectM").Path -replace '\\', '/'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$cmake = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$env:VCPKG_ROOT = "$vs\VC\vcpkg"
$sets = @{ x64 = @('x64', "$libs/deps", 'x64-windows-rel'); x86 = @('Win32', "$libs/deps-x86", 'x86-windows-rel') }

foreach ($a in $(if ($Arch -eq 'both') { 'x64', 'x86' } else { $Arch })) {
    $platform, $deps, $triplet = $sets[$a]
    $out = "$root/build/$a"
    if (-not (Test-Path "$out/CMakeCache.txt")) {
        & $cmake -S $root -B $out -G 'Visual Studio 18 2026' -A $platform `
            "-DCMAKE_TOOLCHAIN_FILE=$($env:VCPKG_ROOT -replace '\\','/')/scripts/buildsystems/vcpkg.cmake" `
            -DVCPKG_MANIFEST_MODE=OFF "-DVCPKG_TARGET_TRIPLET=$triplet" "-DVCPKG_OVERLAY_TRIPLETS=$deps/triplets" `
            "-DVCPKG_INSTALLED_DIR=$deps/installed" -DCMAKE_CONFIGURATION_TYPES=Release `
            "-DCMAKE_INSTALL_PREFIX=$out/install" -DBUILD_TESTING=OFF
        if ($LASTEXITCODE) { throw "Configure $a failed ($LASTEXITCODE)" }
    }
    & $cmake --build $out --config Release --parallel $Jobs --target install
    if ($LASTEXITCODE) { throw "Build $a failed ($LASTEXITCODE)" }
    Copy-Item "$deps/installed/$triplet/bin/glew32.dll" "$out/install/bin" -Force
    # (their terms: these go with the library)
    Copy-Item "$root/LICENSE.txt", "$root/MILKDROP2-LICENSE.txt" "$out/install/bin" -Force
    Write-Host "Done: $out/install/bin/projectM-4.dll"
}
