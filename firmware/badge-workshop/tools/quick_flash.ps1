#requires -Version 5.1
$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
$tool = Join-Path $project 'build\hsflash-PR42-0307cf17\hsflash.exe'
$firmware = Join-Path $project 'output\ws53\fwpkg\pack_all_core\ws53_liteos_app\ws53_liteos_app_all_in_one.fwpkg'
$logDir = Join-Path $project 'logs\quick-flash'

function Get-BadgePort([string]$requested) {
    $portSuffix = '\(' + [regex]::Escape($requested) + '\)$'
    $connected = @(Get-PnpDevice -PresentOnly -Class Ports)
    $device = @($connected | Where-Object { $_.FriendlyName -match $portSuffix })
    if ($device.Count -ne 1) {
        $names = @($connected | Where-Object { $_.FriendlyName -match 'CH9102' } |
            ForEach-Object { $_.FriendlyName })
        if (!$names.Count) { $names = @('无') }
        throw "$requested 未识别为唯一端口。当前在线 CH9102：$($names -join '、')"
    }
    $dev = $device[0]
    $ids = (Get-PnpDeviceProperty -InstanceId $dev.InstanceId -KeyName DEVPKEY_Device_HardwareIds).Data
    if ($dev.Status -ne 'OK' -or $dev.FriendlyName -notmatch 'CH9102' -or
        -not ($ids -match '^USB\\VID_1A86&PID_55D4(?:&|$)')) {
        throw "$requested 对应 $($dev.FriendlyName)，状态 $($dev.Status)，硬件 ID 为 $($ids -join ', ')。请核对胸牌端口。"
    }
    [pscustomobject]@{
        Port = [regex]::Match($dev.FriendlyName, '\((COM\d+)\)$').Groups[1].Value
        InstanceId = $dev.InstanceId
    }
}

function Close-QcomPort([string]$port) {
    $windows = @(Get-Process -Name 'QCOM_V1.6' -ErrorAction SilentlyContinue |
        Where-Object { $_.MainWindowHandle -ne 0 })
    if (!$windows.Count) { return }
    if (-not ('BadgeQcom' -as [type])) {
        # QCOM 1.6 的端口下拉框与开关位于子对话框内。
        Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class BadgeQcom {
    delegate bool Visit(IntPtr h, IntPtr data);
    [DllImport("user32")] static extern bool EnumChildWindows(IntPtr h, Visit visit, IntPtr data);
    [DllImport("user32")] static extern int GetDlgCtrlID(IntPtr h);
    [DllImport("user32")] static extern IntPtr GetDlgItem(IntPtr parent, int id);
    [DllImport("user32")] static extern IntPtr GetParent(IntPtr h);
    [DllImport("user32", CharSet=CharSet.Unicode)] static extern IntPtr SendMessageTimeout(
        IntPtr h, uint msg, IntPtr w, StringBuilder buffer, uint flags, uint ms, out IntPtr result);
    static string Caption(IntPtr h) {
        var buffer = new StringBuilder(80);
        IntPtr result;
        SendMessageTimeout(h, 0x000D, (IntPtr)buffer.Capacity, buffer, 2, 300, out result);
        return buffer.ToString().Trim();
    }
    public static bool Release(IntPtr window, string port) {
        bool closed = false;
        EnumChildWindows(window, delegate(IntPtr h, IntPtr unused) {
            if (GetDlgCtrlID(h) != 1095 || Caption(h) != "Close Port") return true;
            string selected = Caption(GetDlgItem(GetParent(h), 1000));
            if (!String.Equals(selected, port, StringComparison.OrdinalIgnoreCase)
                && selected != port.Substring(3)) return true;
            IntPtr result;
            closed = SendMessageTimeout(h, 0x00F5, IntPtr.Zero, null, 2, 1000, out result) != IntPtr.Zero;
            return false;
        }, IntPtr.Zero);
        return closed;
    }
}
'@
    }
    foreach ($window in $windows) {
        if ([BadgeQcom]::Release($window.MainWindowHandle, $port)) {
            Write-Host "已通知 QCOM 释放 $port"
            Start-Sleep -Milliseconds 200
        }
    }
}

function Write-BadgeFirmware([string]$port, $log) {
    $stage = '打开端口或下载握手'
    $success = $false
    # Windows PowerShell 5.1 会把子进程的 stderr 包装成 ErrorRecord。
    $ErrorActionPreference = 'Continue'
    & $tool write -c ws53 -p $port -b 921600 --switch-after-loader --board hispark_badge --after-reset=hardware -f $firmware 2>&1 |
        ForEach-Object {
            $line = $_.ToString()
            $log.WriteLine($line)
            if ($line -match 'Start download:\s*(.+)') { $stage = "镜像写入 $($Matches[1])" }
            if ($line -match 'Open serial port.*failed') { $stage = '打开端口' }
            if ($line -match '^\s*Write successfully\.?\s*$') { $success = $true }
            if ($line -match 'Start download:|Write successfully|error:|fail|timeout') { Write-Host $line }
        }
    $code = $LASTEXITCODE
    $log.WriteLine("hsflash exit=$code")
    if ($code -ne 0 -or !$success) { throw "$stage 失败（hsflash 退出码 $code）。" }
}

function Confirm-AtReply($serial, [string]$command, [string[]]$patterns, $log) {
    # 硬件复位后 AT 任务可能还未注册，新指令的数据也可能晚于 OK。
    for ($attempt = 1; $attempt -le 3; $attempt++) {
        $log.WriteLine("TX $command (attempt $attempt)")
        $serial.Write($command + [char]13 + [char]10)
        $reply = ''
        $timer = [Diagnostics.Stopwatch]::StartNew()
        do {
            Start-Sleep -Milliseconds 80
            $chunk = $serial.ReadExisting()
            $log.Write($chunk)
            $reply += $chunk
            $text = $reply.Replace([string][char]13, '')
            if ($text -match '(?m)^OK[ \t]*$' -and
                !@($patterns | Where-Object { $text -notmatch $_ }).Count) { return }
        } while ($timer.Elapsed.TotalSeconds -lt 4)
    }
    throw "运行验证失败，$command 未收到完整的预期回读。"
}

function Confirm-Badge($device, $card, $log) {
    $live = Get-BadgePort $device.Port
    if ($live.InstanceId -ne $device.InstanceId) { throw '运行验证前端口对应的设备已更换。' }
    $serial = New-Object System.IO.Ports.SerialPort($live.Port, 115200, 'None', 8, 'One')
    try {
        $serial.DtrEnable = $false
        $serial.RtsEnable = $false
        $serial.Handshake = 'None'
        $serial.Encoding = [Text.Encoding]::UTF8
        $serial.WriteTimeout = 1200
        $serial.Open()
        $nameLine = '{0} / {1} / {2}' -f $card.name, $card.tag, $card.topic
        $cardPattern = '(?m)^' + [regex]::Escape($nameLine) + '\n' +
            [regex]::Escape(($card.icon -join [char]10)) + '$'
        Confirm-AtReply $serial 'AT+BDCARD' @($cardPattern) $log
        $runtimePatterns = @('(?m)^\[runtime\] last_min_s=(?:none|\d+)$',
            '(?m)^\[runtime\] current_s=\d+ interval_s=300 nv_status=0x0$')
        Confirm-AtReply $serial 'AT+BDRUNTIME' $runtimePatterns $log
    } finally { $serial.Dispose() }
}

foreach ($path in @($tool, $firmware)) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "缺少文件 $path" }
}
$card = Get-Content -LiteralPath (Join-Path $project 'main\card.json') -Raw -Encoding UTF8 | ConvertFrom-Json
[void][IO.Directory]::CreateDirectory($logDir)
Write-Host "PH3 胸牌快速烧录  |  921600"
Write-Host "固件 $firmware"
Write-Host "日志 $logDir"
Push-Location -LiteralPath $project
try {
    while ($true) {
        $entry = Read-Host '接好一块胸牌，输入 COM 号（例如 60 或 COM60，Q 退出）'
        if ([string]::IsNullOrWhiteSpace($entry) -or $entry.Trim() -eq 'Q') { break }
        if ($entry.Trim() -notmatch '^(?:COM)?([1-9][0-9]{0,4})$') {
            Write-Host '请输入一个 COM 号，例如 60。'
            continue
        }
        $requested = 'COM' + $Matches[1]
        $logPath = Join-Path $logDir ("{0:yyyyMMdd-HHmmss-fff}-{1}-{2}.log" -f (Get-Date), $requested, $PID)
        $log = [IO.StreamWriter]::new($logPath, $false, [Text.UTF8Encoding]::new($true))
        $log.AutoFlush = $true
        try {
            $device = Get-BadgePort $requested
            $port = $device.Port
            $log.WriteLine("$(Get-Date -Format o) $port $($device.InstanceId)")
            $log.WriteLine("921600 $firmware SHA256=$((Get-FileHash -LiteralPath $firmware).Hash)")
            Close-QcomPort $port
            Write-Host "正在写入 $port，请保持连接。" -ForegroundColor Cyan
            Write-BadgeFirmware $port $log
            Write-Host "写入完成，正在通过 $port 验证名片和续航指令。" -ForegroundColor Cyan
            Confirm-Badge $device $card $log
            $log.WriteLine('PASS')
            Write-Host "$port 烧录并验证通过，可以换下一块。" -ForegroundColor Green
        } catch {
            $log.WriteLine("FAIL $($_.Exception.Message)")
            Write-Host "$requested 未通过。$($_.Exception.Message)" -ForegroundColor Red
            Write-Host '排查后再次输入端口即可重试，速率保持 921600。'
        } finally {
            $log.Dispose()
            Write-Host "本次日志 $logPath"
        }
    }
} finally { Pop-Location }
