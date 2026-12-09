# Build OLD (HEAD~11) gfx from test/_old, reuse CURRENT lvgl objects from test/build
$ErrorActionPreference = 'Continue'
$test = $PSScriptRoot
$repo = Split-Path -Parent $test
$oldgfx = Join-Path $test '_old\ESDBox_IPGUI'
$lv   = Join-Path $repo 'lvgl_simulator\lv_port_pc_eclipse-release-v8.3'
$lvgl = Join-Path $lv 'lvgl'
$out  = Join-Path $test 'build_old'
$gobj = Join-Path $out 'gfx_obj'
$lobj = Join-Path $test 'build\lvgl_obj'
$conf = Join-Path $test 'build\conf'
New-Item -ItemType Directory -Force -Path $out, $gobj | Out-Null
if (!(Test-Path $lobj)) { Write-Host "run build.ps1 first (no lvgl_obj)"; exit 1 }
if (!(Test-Path $oldgfx)) { Write-Host "no old gfx"; exit 1 }

$gincs = @(
    "$oldgfx\Include", "$oldgfx\base\inc", "$oldgfx\base\src",
    "$oldgfx\core\misc", "$oldgfx\core\gfx", "$oldgfx\core\composite",
    "$oldgfx\core\composite\blend_color", "$oldgfx\core\composite\blend_gradient",
    "$oldgfx\core\composite\blend_image", "$oldgfx\core\image",
    "$oldgfx\core\image\decoder", "$oldgfx\core\image\decoder\png",
    "$oldgfx\al\hal", "$oldgfx\al\vfs", "$oldgfx", "$oldgfx\charset",
    "$repo\elNET\inc"
)
$gincFlags = @(); foreach ($p in $gincs) { $gincFlags += "-I$p" }

$gsrc = @()
$gsrc += Get-ChildItem "$oldgfx\core\gfx" -Filter *.c -ErrorAction SilentlyContinue | Where-Object { $_.Name -ne 'ftgrays.c' } | ForEach-Object FullName
$gsrc += Get-ChildItem "$oldgfx\core\composite" -Recurse -Filter *.c -ErrorAction SilentlyContinue | ForEach-Object FullName
$gsrc += Get-ChildItem "$oldgfx\core\misc" -Filter *.c -ErrorAction SilentlyContinue | ForEach-Object FullName
$gsrc += Get-ChildItem "$oldgfx\base\src" -Filter *.c -ErrorAction SilentlyContinue | ForEach-Object FullName
$gsrc += Get-ChildItem "$oldgfx\al\hal" -Filter *.c -ErrorAction SilentlyContinue | ForEach-Object FullName
$i = 0; $gobjs = @()
foreach ($s in $gsrc) {
    $i++
    $o = Join-Path $gobj ("g_{0}.o" -f $i)
    & gcc -O2 -w @gincFlags -c $s -o $o 2>$null
    if ($LASTEXITCODE -eq 0) { $gobjs += $o }
}
Write-Host "OLD gfx compiled: $($gobjs.Count)/$i"
$lib = Join-Path $out 'libbase.a'
if (Test-Path $lib) { Remove-Item $lib }
& ar rcs $lib @gobjs

$exe = Join-Path $out 'all_cmp_old.exe'
$lvObjs = Get-ChildItem $lobj -Filter *.o | ForEach-Object FullName
& gcc -O2 -w -DUSE_OLD_LINE -DLV_CONF_INCLUDE_SIMPLE "-I$conf" "-I$lvgl" "-I$lvgl\src" @gincFlags (Join-Path $test 'all_cmp.c') $lib @lvObjs -o $exe -lm
if ($LASTEXITCODE -ne 0) { Write-Host "LINK FAILED"; exit 1 }
Write-Host "built: $exe"

# run 5x average
$rows = @()
for ($r = 0; $r -lt 5; $r++) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $exe; $psi.RedirectStandardOutput = $true; $psi.UseShellExecute = $false; $psi.CreateNoWindow = $true
    $proc = [System.Diagnostics.Process]::Start($psi)
    try { $proc.PriorityClass = [System.Diagnostics.ProcessPriorityClass]::High } catch {}
    $text = $proc.StandardOutput.ReadToEnd(); $proc.WaitForExit()
    $text -split "`r?`n" | Where-Object { $_ -match '^\w' -and $_ -notmatch '^case' } | ForEach-Object {
        $p = $_ -split ','
        if ($p.Count -ge 4) { $rows += [pscustomobject]@{ case=$p[0]; opa=[int]$p[1]; g=[double]$p[2]; l=[double]$p[3] } }
    }
}
$avg = $rows | Group-Object case,opa | ForEach-Object {
    $g = $_.Group
    [pscustomobject]@{ case=$g[0].case; opa=$g[0].opa; gfx=[math]::Round(($g|Measure-Object -Property g -Average).Average,2) }
}
$res = Join-Path $test 'results_old.csv'
$avg | ForEach-Object { "{0},{1},{2}" -f $_.case,$_.opa,$_.gfx } | Set-Content $res
Write-Host "results: $res"
