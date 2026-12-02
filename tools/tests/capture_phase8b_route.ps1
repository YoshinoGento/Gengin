# Dot-sourced only by the guarded local HWND capture driver, inside its try/finally.
if (!$phase8 -or !$p -or !$h) { throw 'Use the Phase 8-B isolated capture driver.' }
for ($i=0;$i -lt 160 -and [ShotWindow]::GetForegroundWindow() -ne $h;$i++) {
    Guard $false
    Start-Sleep -Milliseconds 500
}
Click 640 637
Start-Sleep -Seconds 2
Shot '01-loading'
Start-Sleep -Seconds 6
Shot '01-entry'
Click 260 657
Start-Sleep -Seconds 3
Shot '02-open'
Click 1100 674
Start-Sleep -Seconds 4
Shot '03-field'
Click 110 274
Aim 603 503
Shot '04-bed'
Click 285 48
Shot '05-terrain'
Click 704 439
Shot '06-gap'
Click 795 551
Shot '07-preview'
Aim 603 503
Shot '08-forecast'
$clip=Start-Process -FilePath $ff -PassThru -WindowStyle Hidden -ArgumentList @('-nostdin','-loglevel','error','-n','-f','lavfi','-i',"gfxcapture=hwnd=${h}:max_framerate=24:capture_cursor=1:capture_border=0,hwdownload,format=bgra",'-t','18','-vf','fps=24,format=yuv420p','-c:v','libx264','-preset','veryfast','-crf','18',("`"$out/water.mp4`""))
Start-Sleep -Seconds 2
Click 165 666
Start-Sleep -Milliseconds 900
Shot '09-confirmed'
Click 1130 667
Aim 603 503
Start-Sleep -Seconds 2
Shot '10-bed'
Start-Sleep -Seconds 3
Shot '11-bed-later'
if(!$clip.WaitForExit(25000) -or $clip.ExitCode -ne 0){throw 'Video capture failed'}
Trace 'End; verification of game states from frames is required.'
