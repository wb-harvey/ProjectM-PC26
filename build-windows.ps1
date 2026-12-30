# Builds this projectM fork for Windows: build\x64\install and build\x86\install (the 32-bit one suits AMPS5).
# Needs Visual Studio 2026 with "Desktop development with C++". All libraries used are included in the vendor folder.
param([ValidateSet('x64', 'x86', 'both')][string]$Arch = 'both', [int]$Jobs = 6)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot -replace '\\', '/'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$cmake = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$platforms = @{ x64 = 'x64'; x86 = 'Win32' }

foreach ($a in $(if ($Arch -eq 'both') { 'x64', 'x86' } else { $Arch })) {
    $out = "$root/build/$a"
    if (-not (Test-Path "$out/CMakeCache.txt")) {
        & $cmake -S $root -B $out -G 'Visual Studio 18 2026' -A $platforms[$a] `
            -DCMAKE_CONFIGURATION_TYPES=Release "-DCMAKE_INSTALL_PREFIX=$out/install" -DBUILD_TESTING=OFF
        if ($LASTEXITCODE) { throw "Configure $a failed ($LASTEXITCODE)" }
    }
    & $cmake --build $out --config Release --parallel $Jobs --target install
    if ($LASTEXITCODE) { throw "Build $a failed ($LASTEXITCODE)" }
    # (their terms: these go with the library)
    Copy-Item "$root/LICENSE.txt", "$root/MILKDROP2-LICENSE.txt" "$out/install/bin" -Force
    Write-Host "Done: $out/install/bin/projectM-4.dll"
}
