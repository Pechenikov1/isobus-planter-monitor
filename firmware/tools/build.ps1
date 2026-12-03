# Компилиране под Windows с ESP-IDF 5.4.5 (C:\Espressif).
# ESP-IDF не приема пътища с кирилица/интервали, затова папката на проекта се показва като P: (subst).
#   powershell -ExecutionPolicy Bypass -File tools\build.ps1            -> компилиране
#   powershell -ExecutionPolicy Bypass -File tools\build.ps1 flash COM5 -> запис и монитор
param([string]$Action = 'build', [string]$Port = 'COM5')

$project = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)   # ...\firmware
$root = Split-Path -Parent $project
if (-not (Test-Path 'P:\')) { subst P: "$root" }
$fw = 'P:\' + (Split-Path -Leaf $project)

$env:IDF_TOOLS_PATH = 'C:\Espressif\tools'
$env:PATH = "C:\Espressif\python311;" + $env:PATH
if (Test-Path 'C:\Espressif\dl\winroots.pem') {
    $env:PIP_CERT = 'C:\Espressif\dl\winroots.pem'
    $env:REQUESTS_CA_BUNDLE = 'C:\Espressif\dl\winroots.pem'
}
. C:\Espressif\frameworks\esp-idf-v5.4.5\export.ps1 *> "$project\build_export.log"

Set-Location $fw
& "$fw\tools\setup_agisostack.ps1"
python tools\gen_pool.py
# CMake и Ninja се викат пряко с пътя през P: (idf.py го превръща обратно в пътя с кирилица)
if (-not (Test-Path "$fw\build\build.ninja")) {
    cmake -G Ninja -S $fw -B "$fw\build" -DIDF_TARGET=esp32s3 -DCCACHE_ENABLE=0
}
ninja -C "$fw\build"
if (($LASTEXITCODE -eq 0) -and ($Action -eq 'flash')) {
    Set-Location "$fw\build"
    python -m esptool --chip esp32s3 -p $Port -b 460800 write_flash "@flash_args"
    python -m esp_idf_monitor -p $Port planter_monitor.elf
}
"EXIT: $LASTEXITCODE"
