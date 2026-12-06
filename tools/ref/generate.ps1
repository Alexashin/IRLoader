param([string]$Scenario)

$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsPath) { throw 'Visual Studio C++ tools were not found' }
$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}
$build = Join-Path $root 'build\ref-render'
cmake -S $PSScriptRoot -B $build -G Ninja '-DCMAKE_BUILD_TYPE=Debug'
if ($LASTEXITCODE -ne 0) { throw 'RefRender configure failed' }
cmake --build $build --target RefRender
if ($LASTEXITCODE -ne 0) { throw 'RefRender build failed' }
$output = Join-Path $root 'tests\data\ref'
$renderer = Join-Path $build 'RefRender_artefacts\Debug\RefRender.exe'
$renderArgs = @($output)
if ($Scenario) { $renderArgs += $Scenario }
& $renderer @renderArgs
if ($LASTEXITCODE -ne 0) { throw 'RefRender failed' }
