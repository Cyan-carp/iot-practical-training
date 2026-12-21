$ErrorActionPreference = 'Stop'

$port = 13389
$ssh = Join-Path $env:WINDIR 'System32\OpenSSH\ssh.exe'
$mstsc = Join-Path $env:WINDIR 'System32\mstsc.exe'

function Show-Error([string]$Message) {
    try {
        Add-Type -AssemblyName System.Windows.Forms
        [System.Windows.Forms.MessageBox]::Show($Message, 'Ubuntu Dev Remote Desktop', 'OK', 'Error') | Out-Null
    } catch {}
}

function Test-LocalPort([int]$Port) {
    $client = $null
    try {
        $client = New-Object System.Net.Sockets.TcpClient
        $iar = $client.BeginConnect('127.0.0.1', $Port, $null, $null)
        if (-not $iar.AsyncWaitHandle.WaitOne(300, $false)) { return $false }
        $client.EndConnect($iar)
        return $true
    } catch {
        return $false
    } finally {
        if ($client) { $client.Close() }
    }
}

if (-not (Test-Path $ssh)) { Show-Error "OpenSSH client not found: $ssh"; exit 1 }
if (-not (Test-Path $mstsc)) { Show-Error "mstsc.exe not found: $mstsc"; exit 1 }

$tunnel = $null
try {
    if (-not (Test-LocalPort $port)) {
        $sshArgs = @(
            '-N',
            '-o', 'ExitOnForwardFailure=yes',
            '-o', 'ConnectTimeout=10',
            '-o', 'ServerAliveInterval=30',
            '-o', 'ServerAliveCountMax=3',
            '-L', "${port}:127.0.0.1:3389",
            'ubuntu-dev'
        )
        $tunnel = Start-Process -FilePath $ssh -ArgumentList $sshArgs -WindowStyle Hidden -PassThru
        $ready = $false
        for ($i = 0; $i -lt 40; $i++) {
            Start-Sleep -Milliseconds 500
            if (Test-LocalPort $port) { $ready = $true; break }
            if ($tunnel.HasExited) { break }
        }
        if (-not $ready) {
            $code = if ($tunnel.HasExited) { $tunnel.ExitCode } else { 'timeout' }
            Show-Error "SSH tunnel failed to start (exit: $code). Check network and 'ubuntu-dev' SSH config."
            exit 1
        }
    }

    $rdp = Start-Process -FilePath $mstsc -ArgumentList @("/v:127.0.0.1:$port", '/w:1366', '/h:768') -PassThru
    $rdp.WaitForExit()
}
catch {
    Show-Error ('Launch failed: ' + $_.Exception.Message)
}
finally {
    if ($tunnel -and -not $tunnel.HasExited) {
        try { Stop-Process -Id $tunnel.Id -Force -ErrorAction SilentlyContinue } catch {}
    }
}
