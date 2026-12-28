# Pictures one window of the port, by process id: shot.ps1 <pid> <png>
param([int]$Id, [string]$Out)
Add-Type -AssemblyName System.Drawing
Add-Type 'using System; using System.Runtime.InteropServices; public class N { [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f); [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, int[] r); [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }'
[void][N]::SetProcessDPIAware(); $h = (Get-Process -Id $Id).MainWindowHandle; $r = New-Object int[] 4; [void][N]::GetWindowRect($h, $r)
$b = New-Object System.Drawing.Bitmap ($r[2] - $r[0]), ($r[3] - $r[1]); $g = [System.Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc()
[void][N]::PrintWindow($h, $dc, 2); $g.ReleaseHdc($dc); $b.Save($Out)
