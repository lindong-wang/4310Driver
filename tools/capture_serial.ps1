param(
    [string]$Port = "COM5",
    [int]$Baud = 3000000,
    [double]$Seconds = 5,
    [string]$Out = "tools\out\capture.csv"
)

# 原始字节落盘，不做逐行解析（3Mbaud 下 PS 逐行处理会丢数据）
$ErrorActionPreference = "Stop"
$dir = Split-Path -Parent $Out
if ($dir -and -not (Test-Path $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }

$sp = New-Object System.IO.Ports.SerialPort
$sp.PortName = $Port
$sp.BaudRate = $Baud
$sp.Parity = [System.IO.Ports.Parity]::None
$sp.DataBits = 8
$sp.StopBits = [System.IO.Ports.StopBits]::One
$sp.ReadBufferSize = 1MB
$sp.ReadTimeout = 500

$sp.Open()
$sp.DiscardInBuffer()

$fs = [System.IO.File]::Create((Resolve-Path -LiteralPath ".").Path + "\" + $Out)
$buf = New-Object byte[] 65536
$end = (Get-Date).AddSeconds($Seconds)
$bytes = 0

while ((Get-Date) -lt $end) {
    try {
        $n = $sp.Read($buf, 0, $buf.Length)
        if ($n -gt 0) {
            $fs.Write($buf, 0, $n)
            $bytes += $n
        }
    } catch [System.TimeoutException] {
        continue
    }
}

$fs.Close()
$sp.Close()
"captured $bytes bytes -> $Out"
