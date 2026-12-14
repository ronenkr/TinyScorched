param([int]$Track = 0)
# Builds the headless autopilot test for one track, runs it, prints the log, converts shots to PNG.
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
cmd /c .\build.bat test $Track 2>&1 | Select-String -Pattern 'error|warning C|unresolved|Final file size'
$out = Join-Path $root "build\t$Track"
New-Item -ItemType Directory -Force $out | Out-Null
Set-Location $out
Remove-Item *.bmp, *.png, log.txt -ErrorAction SilentlyContinue
$sw = [Diagnostics.Stopwatch]::StartNew()
$p = Start-Process (Join-Path $root 'build\test.exe') -PassThru -WorkingDirectory $out
if (-not $p.WaitForExit(180000)) { Stop-Process -Id $p.Id; "TIMEOUT" }
"elapsed: {0:N1}s exit={1}" -f $sw.Elapsed.TotalSeconds, $p.ExitCode
if (Test-Path log.txt) { Get-Content log.txt }
Add-Type -AssemblyName System.Drawing
Get-ChildItem *.bmp | ForEach-Object {
    $b = [System.Drawing.Bitmap]::new($_.FullName)
    $png = [IO.Path]::ChangeExtension($_.FullName, 'png')
    $b.Save($png, [System.Drawing.Imaging.ImageFormat]::Png); $b.Dispose()
    $png
}
