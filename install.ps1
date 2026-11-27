param(
  [string]$Configuration = "Release",
  [string]$Platform = "Win32"
)

$appVersion = "1.0.0.0"

$appxSuffix = switch ($Configuration) {
  "Debug" { "_Debug" }
  default { "" }
}

Get-AppxPackage *LuaManager.App* | Remove-AppxPackage
$packageDir = "output\appx\LuaManager_${appVersion}_${Platform}${appxSuffix}_Test"
$packageName = "LuaManager_${appVersion}_${Platform}${appxSuffix}.appx"
Add-AppxPackage -Path (Join-Path $packageDir $packageName)
