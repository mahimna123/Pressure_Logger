# List serial ports — run on Windows to find ESP32 upload port
$pio = "$env:APPDATA\Python\Python312\Scripts\pio.exe"
if (Test-Path $pio) {
    Write-Host "PlatformIO devices:"
    & $pio device list
} else {
    Write-Host "PlatformIO not found. Install: py -m pip install platformio"
}
Write-Host ""
Write-Host "Windows COM ports:"
Get-CimInstance Win32_SerialPort | Select-Object DeviceID, Name | Format-Table -AutoSize
