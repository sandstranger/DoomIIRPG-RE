$ErrorActionPreference = 'Stop'

$csc = 'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path $csc)) { throw "csc.exe not found" }

$gac = 'C:\WINDOWS\Microsoft.Net\assembly\GAC_MSIL'
$refs = @(
    (Join-Path $gac 'System.IO.Compression\v4.0_4.0.0.0__b77a5c561934e089\System.IO.Compression.dll'),
    (Join-Path $gac 'System.IO.Compression.FileSystem\v4.0_4.0.0.0__b77a5c561934e089\System.IO.Compression.FileSystem.dll')
)
foreach ($r in $refs) { if (-not (Test-Path $r)) { throw "Missing reference: $r" } }

$src  = Join-Path $PSScriptRoot 'LocTool.cs'
$out  = Join-Path $PSScriptRoot 'LocTool.exe'

$argList = @('/nologo', '/target:exe', ('/out:' + $out), '/langversion:5')
foreach ($r in $refs) { $argList += ('/r:' + $r) }
$argList += $src

& $csc @argList
if ($LASTEXITCODE -ne 0) { throw "csc failed with $LASTEXITCODE" }

Write-Output ("Built " + $out)
