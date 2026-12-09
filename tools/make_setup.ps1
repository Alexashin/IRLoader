# Release-сборка и из неё установщик и zip-архивы в build\dist.
#   .\tools\make_setup.ps1 [-Iscc <путь к ISCC.exe>]
# Порядок: плагин → движок (Inno Setup) → окно установщика с движком внутри.
# Подпись Authenticode не настроена.
param([string]$Iscc = (Join-Path $env:USERPROFILE 'InnoSetup\ISCC.exe'))
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
$version = ([regex]::Match((Get-Content (Join-Path $root 'CMakeLists.txt') -Raw), 'project\(IRLoader VERSION ([0-9.]+)')).Groups[1].Value
# Заодно поднимает окружение Visual Studio для cmake ниже
& (Join-Path $PSScriptRoot 'build.ps1') -Config Release
$build = Join-Path $root 'build\Release'
$art = Join-Path $build 'IRLoader_artefacts\Release'
$vst3 = Join-Path $art 'VST3\GuitarImpulseLoader 2.vst3'
$exe = Join-Path $art 'Standalone\GuitarImpulseLoader 2.exe'
foreach ($need in @($vst3, $exe)) {
    if (-not (Test-Path $need)) { throw "не найдено: $need" }
}
if (-not (Test-Path $Iscc)) { throw "нет Inno Setup: $Iscc" }

$dist = Join-Path $root 'build\dist'
$stage = Join-Path $dist "stage-$version"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $stage 'licenses') | Out-Null
Copy-Item $vst3 $stage -Recurse
Copy-Item $exe $stage
Copy-Item (Join-Path $root 'assets\fonts\OFL-*.txt') (Join-Path $stage 'licenses')
# BOM, чтобы любой Блокнот прочитал русский текст
$text = [IO.File]::ReadAllText((Join-Path $root 'docs\INSTRUCTION.md'), [Text.Encoding]::UTF8)
[IO.File]::WriteAllText((Join-Path $stage 'Инструкция.txt'), $text, (New-Object Text.UTF8Encoding $true))

& $Iscc /Qp "/DAppVersion=$version" "/DSourceDir=$stage" "/DOutDir=$stage" (Join-Path $root 'tools\setup\irloader.iss')
if ($LASTEXITCODE -ne 0) { throw 'сборка движка установки не прошла' }

$engine = (Join-Path $stage 'IRLoader-2-Engine.exe') -replace '\\', '/'
cmake -S $root -B $build "-DIRLOADER_PAYLOAD=$engine"
if ($LASTEXITCODE -ne 0) { throw 'cmake configure установщика не прошёл' }
cmake --build $build --target IRLoaderSetup IRLoaderSetupSnapshot
$built = $LASTEXITCODE
# Обычная сборка не должна зависеть от временного движка
cmake -S $root -B $build -UIRLOADER_PAYLOAD | Out-Null
if ($built -ne 0) { throw 'сборка окна установщика не прошла' }
$setupExe = Join-Path $build 'tools\installer\IRLoaderSetup_artefacts\Release\IRLoader 2 Setup.exe'
Copy-Item $setupExe (Join-Path $dist "IRLoader-2-Setup-$version.exe") -Force

# Архивы для установки вручную. bsdtar из Windows пишет пути с прямыми слэшами, в отличие от Compress-Archive
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'
foreach ($pack in @(@('VST3', 'GuitarImpulseLoader 2.vst3'), @('Standalone', 'GuitarImpulseLoader 2.exe'))) {
    $zip = Join-Path $dist "IRLoader-$version-$($pack[0])-Windows.zip"
    if (Test-Path $zip) { Remove-Item $zip -Force }
    & $tar -a -c -f $zip -C $stage $pack[1] licenses
    if ($LASTEXITCODE -ne 0) { throw "не удалось собрать $zip" }
}
Copy-Item (Join-Path $stage 'Инструкция.txt') (Join-Path $dist "IRLoader-$version-Instruction.md") -Force
Remove-Item $stage -Recurse -Force

Write-Host "Готово: build\dist\IRLoader-2-Setup-$version.exe"
