[CmdletBinding()]
param(
    [string]$BuildDir = 'build/desktop',
    [string]$OutputDir = 'out/AsmadeLightboard-win64'
)

$ErrorActionPreference = 'Stop'
$source = Join-Path $BuildDir 'AsmadeLightboard.exe'
if (!(Test-Path -LiteralPath $source -PathType Leaf)) {
    throw "Release executable missing: $source"
}
if ((Test-Path -LiteralPath "$OutputDir.zip") -or
    ((Test-Path -LiteralPath $OutputDir) -and
     (Get-ChildItem -LiteralPath $OutputDir -Force))) {
    throw 'Choose an empty -OutputDir to avoid mixing different releases.'
}

$qt = (Get-Command qmake.exe -CommandType Application).Source
$bin = & $qt -query QT_INSTALL_BINS
$plugins = & $qt -query QT_INSTALL_PLUGINS
$compiler = Split-Path (Get-Command g++.exe -CommandType Application).Source
$folder = New-Item -ItemType Directory -Path $OutputDir -Force
Copy-Item -LiteralPath $source -Destination $folder.FullName
foreach ($dll in 'Qt5Core', 'Qt5Gui', 'Qt5Widgets', 'Qt5SerialPort') {
    Copy-Item -LiteralPath "$bin/$dll.dll" -Destination $folder.FullName
}
foreach ($dll in 'libgcc_s_seh-1', 'libstdc++-6', 'libwinpthread-1') {
    Copy-Item -LiteralPath "$compiler/$dll.dll" -Destination $folder.FullName
}
foreach ($plugin in 'platforms/qwindows.dll', 'styles/qwindowsvistastyle.dll') {
    $target = Join-Path $folder.FullName $plugin
    New-Item -ItemType Directory -Path (Split-Path $target) | Out-Null
    Copy-Item -LiteralPath "$plugins/$plugin" -Destination $target
}
Set-Content -Path "$OutputDir/qt.conf" -Encoding ascii `
    -Value @('[Paths]', 'Prefix=.', 'Plugins=.')
Compress-Archive -LiteralPath $folder.FullName -DestinationPath "$OutputDir.zip"
Get-FileHash -LiteralPath "$OutputDir.zip" -Algorithm SHA256
