# DIAGNOSTIC ONLY (wip/duel-ci-diag): find the unit test that hangs on Windows.
# Phase 1: run mtg-test once per test source file with a per-process limit.
# Phase 2: for each file that timed out (or did not print a doctest summary), run each of its
#          test cases alone with a per-process limit, and name the ones that hang.
$ErrorActionPreference = 'Continue'
$exe = (Resolve-Path 'build\Release\mtg-test.exe').Path
$scratch = Join-Path $env:RUNNER_TEMP 'mtgdiag'
New-Item -ItemType Directory -Force -Path $scratch | Out-Null

function Run-Mtg([string]$argStr, [int]$limitSec) {
    $id = [guid]::NewGuid().ToString('N')
    $out = Join-Path $scratch "$id.out"
    $err = Join-Path $scratch "$id.err"
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $exe -ArgumentList $argStr -NoNewWindow -PassThru `
        -RedirectStandardOutput $out -RedirectStandardError $err
    $null = $p.Handle
    $done = $p.WaitForExit($limitSec * 1000)
    if (-not $done) { try { $p.Kill($true) } catch {} ; Start-Sleep -Seconds 2 }
    $sw.Stop()
    $text = ''
    if (Test-Path $out) { $text = Get-Content $out -Raw }
    $code = $null
    if ($done) { $code = $p.ExitCode }
    return [pscustomobject]@{ Done = $done; Code = $code; Sec = [math]::Round($sw.Elapsed.TotalSeconds, 1);
                              Text = $text; Summary = ($text -match '\[doctest\] Status:') }
}

$files = Get-ChildItem 'test\unit' -Filter '*.cpp' | Sort-Object Name
$suspect = @()
Write-Host "== phase 1: $($files.Count) files"
foreach ($f in $files) {
    $r = Run-Mtg "--source-file=*$($f.Name)" 600
    $tag = 'ok'
    if (-not $r.Done) { $tag = 'TIMEOUT' }
    elseif (-not $r.Summary) { $tag = 'NO-SUMMARY' }
    elseif ($r.Code -ne 0) { $tag = "FAIL($($r.Code))" }
    Write-Host ("{0,8}s {1,-10} {2}" -f $r.Sec, $tag, $f.Name)
    if ($tag -ne 'ok') {
        $suspect += $f.Name
        $tail = ($r.Text -split "`n" | Select-Object -Last 25) -join "`n"
        Write-Host "---- tail of $($f.Name) ----`n$tail`n----"
    }
}
Write-Host "== suspects: $($suspect -join ', ')"

foreach ($name in $suspect) {
    $lst = Run-Mtg "--list-test-cases --source-file=*$name" 120
    $cases = @()
    $inList = $false
    foreach ($line in ($lst.Text -split "`r?`n")) {
        if ($line -match '^\[doctest\] listing all test case names') { $inList = $true; continue }
        if (-not $inList) { continue }
        if ($line -match '^=+$') { if ($cases.Count -gt 0) { break } else { continue } }
        if ($line -match '^\[doctest\]') { break }
        if ($line.Trim() -ne '') { $cases += $line }
    }
    Write-Host "== phase 2: $name ($($cases.Count) cases)"
    foreach ($c in $cases) {
        $pat = $c -replace '[,"\\\[\]]', '?'
        $r = Run-Mtg "`"--test-case=$pat`" `"--source-file=*$name`"" 300
        $tag = 'ok'
        if (-not $r.Done) { $tag = 'TIMEOUT' }
        elseif (-not $r.Summary) { $tag = 'NO-SUMMARY' }
        elseif ($r.Code -ne 0) { $tag = "FAIL($($r.Code))" }
        Write-Host ("{0,8}s {1,-10} {2}" -f $r.Sec, $tag, $c)
        if ($tag -ne 'ok') {
            $tail = ($r.Text -split "`n" | Select-Object -Last 25) -join "`n"
            Write-Host "---- tail ----`n$tail`n----"
        }
    }
}
Write-Host "== done"
