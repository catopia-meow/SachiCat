.\wgc.exe
New-Item HKCU:\Software\KuroCat -Force | Out-Null
foreach ($green in 0, 1) { foreach ($exe in 'old', 'new') {
  New-ItemProperty HKCU:\Software\KuroCat GreenScreenCapture -Value $green -PropertyType DWord -Force | Out-Null
  $p = Start-Process ".\SachiCat-$exe.exe" -ArgumentList '--no-elevate' -PassThru; Start-Sleep 5
  .\wgc.exe "cat $exe, green $green"; Stop-Process -Id $p.Id -Force; Start-Sleep 1
} }
exit 0
