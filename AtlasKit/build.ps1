$ErrorActionPreference='Stop'
Set-Location "$PSScriptRoot\.."
$env:ARDUINO_DIRECTORIES_DATA="$PWD\buildtools\data"
$env:ARDUINO_DIRECTORIES_USER="$PWD\buildtools\user"
$lib='build.extra_libs="'+$PWD+'\AtlasKit\engine\libatlasmp.a"'
& .\buildtools\arduino-cli.exe compile --jobs 5 --fqbn esp32:esp32:esp32s3:FlashSize=8M,PSRAM=enabled,PartitionScheme=default_8MB,USBMode=default --build-property $lib --build-path buildtools/atlasout Atlas
if($LASTEXITCODE){throw "Atlas build failed"}
Copy-Item buildtools/atlasout/Atlas.ino.bin AtlasKit/Atlas.bin -Force
(Get-FileHash AtlasKit/Atlas.bin).Hash | Set-Content AtlasKit/Atlas.bin.sha256 -Encoding ascii
