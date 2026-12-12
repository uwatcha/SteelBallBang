# Claude作成（2026-12-12）: 超低画質設定を Windows のゲーム設定フォルダへ置く / 戻す
#   置く : powershell -ExecutionPolicy Bypass -File .\Install-LowSpec.ps1
#   戻す : powershell -ExecutionPolicy Bypass -File .\Install-LowSpec.ps1 -Remove
param([switch]$Remove)
$dir = Join-Path $env:LOCALAPPDATA 'BallController\Saved\Config\Windows'
$files = 'Engine.ini','GameUserSettings.ini'
New-Item -ItemType Directory -Force $dir | Out-Null
foreach ($f in $files) {
  $dst = Join-Path $dir $f; $bak = "$dst.bak"
  if ($Remove) {
    if (Test-Path $bak) { Move-Item -Force $bak $dst } elseif (Test-Path $dst) { Remove-Item $dst }
  } else {
    if ((Test-Path $dst) -and -not (Test-Path $bak)) { Copy-Item $dst $bak }
    Copy-Item -Force (Join-Path $PSScriptRoot $f) $dst
  }
}
Write-Host ($(if ($Remove) {'元に戻しました'} else {"置きました: $dir"}))
