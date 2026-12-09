# Сборка IRLoader на Windows: подхватывает окружение Visual Studio, конфигурирует CMake (Ninja) и собирает.
#   .\tools\build.ps1                    Debug
#   .\tools\build.ps1 -Config Release
#   .\tools\build.ps1 -Config Asan       Debug с AddressSanitizer
#   .\tools\build.ps1 -Clean             пересоздать каталог сборки
param(
    [ValidateSet('Debug', 'Release', 'Asan')][string]$Config = 'Debug',
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsPath) { throw 'Visual Studio с нагрузкой "C++ desktop" не найдена' }
$env:PATH += ";" + (Split-Path $vswhere)

$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}

# Ninja узнаёт о включённых .h по строкам cl на русском. Без UTF-8 в консоли CMake запоминает их
# искажёнными, и правки заголовков перестают пересобираться.
chcp.com 65001 | Out-Null

$build = Join-Path $root "build\$Config"
if ($Clean -and (Test-Path $build)) { Remove-Item $build -Recurse -Force }

$type = if ($Config -eq 'Release') { 'Release' } else { 'Debug' }
$asan = if ($Config -eq 'Asan') { 'ON' } else { 'OFF' }
cmake -S $root -B $build -G Ninja "-DCMAKE_BUILD_TYPE=$type" "-DIRLOADER_ASAN=$asan"
if ($LASTEXITCODE -ne 0) { throw 'cmake configure не прошёл' }

cmake --build $build
if ($LASTEXITCODE -ne 0) { throw 'сборка не прошла' }

Write-Host "`nГотово: $build" -ForegroundColor Green
