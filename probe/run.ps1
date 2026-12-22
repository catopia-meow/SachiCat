function Show($t) { Write-Host "=== $t"; .\probe.exe show }
$k = 'HKCU:\Software\KuroCat'
Show 'start'
Write-Host '=== set'; .\probe.exe set
Show 'after probe ended'
Add-Type -Namespace W -Name U -MemberDefinition '[DllImport("user32.dll")] public static extern bool SystemParametersInfo(uint a,uint b,IntPtr c,uint d);'
[W.U]::SystemParametersInfo(0x57,0,[IntPtr]::Zero,0) | Out-Null
Show 'after SPI_SETCURSORS'
New-Item $k -Force | Out-Null; New-ItemProperty $k CatCursors -Value 1 -PropertyType DWord -Force | Out-Null
$p = Start-Process ..\windows\SachiCat.exe -PassThru
foreach ($s in 1,2,3) { Start-Sleep 2; Show "app running, try $s"; Get-CimInstance Win32_Process -Filter "Name='SachiCat.exe'" | % { "$($_.ProcessId) $($_.CommandLine)" } }
Stop-Process -Id $p.Id -Force; Start-Sleep 2
Show 'app killed'; Get-CimInstance Win32_Process -Filter "Name='SachiCat.exe'" | % { "$($_.ProcessId) $($_.CommandLine)" }
