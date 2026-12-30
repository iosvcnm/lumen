# tools/version-check.ps1 — 版本一致性校验：src/lumen.h 的 APP_VERSION 是唯一源
# 用法（build.bat 内调用）：powershell -NoProfile -ExecutionPolicy Bypass -File tools\version-check.ps1
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$h = Join-Path $root 'src\lumen.h'
$rc = Join-Path $root 'lumen.rc'
$appv = (Select-String -Path $h -Pattern '#define APP_VERSION L"([0-9.]+)"').Matches[0].Groups[1].Value
$rcv  = (Select-String -Path $rc -Pattern 'VALUE "FileVersion", "([0-9.]+)"').Matches[0].Groups[1].Value
if (-not $appv) { Write-Output 'VERSION CHECK FAILED: APP_VERSION not found in src\lumen.h'; exit 1 }
if ($appv -ne $rcv) {
  Write-Output "VERSION MISMATCH: src\lumen.h APP_VERSION=$appv  vs  lumen.rc FileVersion=$rcv"
  Write-Output 'Update lumen.rc (FILEVERSION/PRODUCTVERSION/FileVersion) together with APP_VERSION.'
  exit 1
}
Write-Output "version ok: $appv"
exit 0
