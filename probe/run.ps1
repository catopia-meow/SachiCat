function Arrow($t) { Write-Host "=== $t"; .\probe.exe show | Select-String '^SM_|^32512|^32514|^32649' | % { "$_" } }
$k = 'HKCU:\Software\KuroCat'; $c='HKCU:\Control Panel\Cursors'
Add-Type -Namespace W -Name U -MemberDefinition '[DllImport("user32.dll")] public static extern bool SystemParametersInfo(uint a,uint b,IntPtr c,uint d);'
New-Item $k -Force | Out-Null; New-ItemProperty $k CatCursors -Value 1 -PropertyType DWord -Force | Out-Null
Arrow 'start'
foreach ($exe in 'SachiCat-old','SachiCat-trial2') { foreach ($size in 48) {
  New-ItemProperty $c CursorBaseSize -Value $size -PropertyType DWord -Force | Out-Null
  $p = Start-Process ".\$exe.exe" -PassThru; Start-Sleep 5; Arrow "$exe size $size"
  [W.U]::SystemParametersInfo(0x57,0,[IntPtr]::Zero,0) | Out-Null; Start-Sleep 5; Arrow "$exe size $size, 5 s after a silent reset"
  Stop-Process -Id $p.Id -Force; Start-Sleep 1; Arrow "$exe killed"
} }
Remove-ItemProperty $k CatCursors; $p = Start-Process ".\SachiCat-old.exe" -PassThru; Start-Sleep 3; $q = Start-Process ".\SachiCat-trial2.exe" -PassThru; Start-Sleep 4; "old gone: $($p.HasExited), new gone: $($q.HasExited)"
Write-Host '=== log'; Get-Content .\SachiCat-pointers.log -Encoding utf8
