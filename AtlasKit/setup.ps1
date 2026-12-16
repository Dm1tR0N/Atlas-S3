# Windows / PowerShell. Use an isolated Arduino tree next to the repository.
$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot\.."
$env:ARDUINO_DIRECTORIES_DATA="$PWD\buildtools\data"
$env:ARDUINO_DIRECTORIES_USER="$PWD\buildtools\user"
$cli = "$PWD\buildtools\arduino-cli.exe"
if (!(Test-Path $cli)) { throw "Copy arduino-cli.exe to buildtools first" }
function Invoke-AtlasArduino {
    & $cli @args
    if ($LASTEXITCODE) {throw "arduino-cli failed"}
}
$index="https://espressif.github.io/arduino-esp32/package_esp32_index.json"
Invoke-AtlasArduino core update-index --additional-urls $index
Invoke-AtlasArduino core install esp32:esp32@3.0.7 --additional-urls $index
Invoke-AtlasArduino lib update-index
foreach ($library in @("Adafruit BusIO@1.17.4","Adafruit GFX Library@2.0.1","Adafruit ST7735 and ST7789 Library@1.12.0","NimBLE-Arduino@2.3.6","PNGdec@1.1.6","JPEGDEC@1.8.5","ArduinoJson@7.4.3")) {
    Invoke-AtlasArduino lib install --no-deps $library
}
