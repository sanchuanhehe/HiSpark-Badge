import hashlib
import ipaddress
import re
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

BASE = Path(__file__).resolve().parent
PUBLIC = BASE / "public"
PORT = 8765
FILES = frozenset((BASE / "allowed.txt").read_text().splitlines())


def cmd_launcher(command):
    """Both CMD entry points pass the drive as data, never as PowerShell code."""
    return "\r\n".join([
        "@echo off",
        "setlocal EnableExtensions DisableDelayedExpansion",
        'set "PH3_LAUNCH_DRIVE="',
        'if not "%~3"=="" goto usage',
        'if /i "%~1"=="-Drive" goto drive',
        'if not "%~1%~2"=="" goto usage',
        'goto start',
        ':drive',
        'if "%~2"=="" goto usage',
        'set "PH3_LAUNCH_DRIVE=%~2"',
        ':start',
        'pushd "%~dp0" || exit /b 1',
        "echo HiSpark PH3 - Windows x64",
        'set "PWS=%SystemRoot%\\System32\\WindowsPowerShell\\v1.0\\powershell.exe"',
        'if defined PROCESSOR_ARCHITEW6432 set "PWS=%SystemRoot%\\Sysnative\\WindowsPowerShell\\v1.0\\powershell.exe"',
        '"%PWS%" -NoLogo -NoProfile -Command "$selected=@{}; if ($env:PH3_LAUNCH_DRIVE) { $selected.Drive=$env:PH3_LAUNCH_DRIVE }; ' + command + '"',
        'set "rc=%errorlevel%"',
        'popd',
        'if not "%rc%"=="0" echo PH3 setup failed. See the error above.',
        "pause",
        "exit /b %rc%",
        ":usage",
        "echo Usage: %~nx0 [-Drive C]",
        "exit /b 2",
        "",
    ])


def make_launchers(address):
    """Use the actual bound address, never the browser's Host header."""
    digest = hashlib.sha256((PUBLIC / "install.ps1").read_bytes()).hexdigest()
    manifest = (PUBLIC / "SHA256SUMS.txt").read_text().splitlines()
    if f"{digest}  install.ps1" not in manifest:
        raise ValueError("Installer checksum mismatch")
    script = """[CmdletBinding()]param([Alias('Drive')][string]$Ph3InstallDrive)
& {
  $ErrorActionPreference = 'Stop'
  $ProgressPreference = 'SilentlyContinue'
  $ph3 = '__URL__'
  $ph3Local = $null
  $client = New-Object System.Net.WebClient
  $sha = [Security.Cryptography.SHA256]::Create()
  try {
    $client.Proxy = $null
    $bytes = $client.DownloadData($ph3 + '/install.ps1')
    $actual = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-','')
    if ($actual -ne '__DIGEST__') { throw 'Installer SHA256 mismatch. Get the latest launcher from the PH3 classroom page.' }
    $source = [Text.Encoding]::UTF8.GetString($bytes)
  } finally {
    $sha.Dispose()
    $client.Dispose()
  }
  $options = @{}
  if ($Ph3InstallDrive) { $options.Drive = $Ph3InstallDrive }
  & ([ScriptBlock]::Create($source)) @options
}""".replace("__URL__", address).replace("__DIGEST__", digest)
    command = ""
    for line in script.splitlines():
        line = line.strip()
        sep = " " if command.endswith("{") or line.startswith("}") else "; "
        command += (sep if command else "") + line
    # Keep the command in one quoted argument and leave system policy untouched.
    cmd = cmd_launcher("& { " + command + " } @selected")
    return {
        "setup.ps1": (script + "\n").encode("ascii"),
        "PH3-Install.cmd": cmd.encode("ascii"),
    }


def interface():
    info = subprocess.check_output(["/sbin/ifconfig", "en0"], text=True)
    for ip, mask in re.findall(r"inet ([\d.]+) netmask (0x[\da-f]+)", info):
        net = ipaddress.ip_interface(f"{ip}/{int(mask, 16).bit_count()}")
        if any(
            net.ip in ipaddress.ip_network(n)
            for n in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")
        ):
            return ip, net.network
    return None


class Request(BaseHTTPRequestHandler):
    server_version = "PH3"
    sys_version = ""

    def do_HEAD(self):
        self.serve(False)

    def do_GET(self):
        try:
            self.serve(True)
        except (BrokenPipeError, ConnectionResetError, TimeoutError):
            pass

    def serve(self, body):
        route = urlsplit(self.path).path
        name = route[1:] or "index.html"
        path = PUBLIC / name
        if name not in FILES or (
            name not in self.server.launchers
            and (path.is_symlink() or not path.is_file())
        ):
            return self.send_error(404)
        inline = name in ("index.html", "install.ps1", "setup.ps1", "SHA256SUMS.txt")
        data = self.server.launchers.get(name)
        if name == "index.html":
            data = path.read_bytes().replace(b"__URL__", self.server.address.encode())
        size = len(data) if data else path.stat().st_size
        start, end = 0, size - 1
        r = self.headers.get("Range", "") if not inline and data is None else ""
        if r:
            m = re.fullmatch(r"bytes=(\d{1,15})-(\d{0,15})", r)
            if m:
                start = int(m[1])
                end = min(end, int(m[2] or end))
            if not m or start > end:
                self.send_response(416)
                self.send_header("Content-Range", f"bytes */{size}")
                self.end_headers()
                return
        self.send_response(206 if r else 200)
        if r:
            self.send_header("Content-Range", f"bytes {start}-{end}/{size}")
        if not inline:
            if data is None:
                self.send_header("Accept-Ranges", "bytes")
            self.send_header("Content-Disposition", f'attachment; filename="{name}"')
        self.send_header(
            "Content-Type",
            ("text/html" if name == "index.html" else "text/plain") + "; charset=utf-8"
            if inline
            else "application/octet-stream",
        )
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(end - start + 1))
        self.end_headers()
        if not body:
            return
        if data:
            return self.wfile.write(data)
        with path.open("rb") as f:
            self.connection.sendfile(f, offset=start, count=end - start + 1)


class Server(ThreadingHTTPServer):
    request_queue_size = 100

    def verify_request(self, request, addr):
        request.settimeout(45)
        return ipaddress.ip_address(addr[0]) in self.network


def main():
    current = server = None
    while True:
        try:
            net = interface()
            if net != current:
                if server:
                    server.shutdown()
                    server.server_close()
                    server = current = None
                (BASE / "url.txt").unlink(missing_ok=True)
                if net:
                    ip, network = net
                    launchers = make_launchers(f"http://{ip}:{PORT}")
                    server = Server((ip, PORT), Request)
                    server.launchers = launchers
                    server.network = network
                    server.address = f"http://{ip}:{PORT}"
                    threading.Thread(target=server.serve_forever, daemon=True).start()
                    (BASE / "url.txt").write_text(server.address + "\n")
                    print(server.address, network, flush=True)
                    current = net
        except (OSError, ValueError, subprocess.CalledProcessError) as e:
            print(e, flush=True)
        time.sleep(4)


if __name__ == "__main__":
    main()
