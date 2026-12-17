$root = "C:\Users\GamerDad\XboxEmu"
$sdk = "C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64"
$pfx = Join-Path $root "GameVault\cert\GameVault.pfx"
$pw = & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "GameVault\pfx_password.ps1")
$appx = Get-ChildItem "$PSScriptRoot\AppPackages" -Recurse -Filter "duckstation-uwp_*.appx" | Sort-Object LastWriteTime -Descending | Select-Object -First 1
& "$sdk\signtool.exe" sign /fd SHA256 /a /f $pfx /p $pw $appx.FullName
(Get-AuthenticodeSignature $appx.FullName).Status
$appx.FullName
