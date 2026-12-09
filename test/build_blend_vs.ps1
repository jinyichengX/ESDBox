# build_blend_vs.ps1 — HEAD fast version vs disk simplified version
$ErrorActionPreference = 'Continue'
$repo = Split-Path -Parent $PSScriptRoot
$out  = Join-Path $PSScriptRoot 'build_blend_vs'
Remove-Item -Recurse -Force $out -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $out | Out-Null

$lv   = Join-Path $repo 'lvgl_simulator\lv_port_pc_eclipse-release-v8.3'
$lvgl = Join-Path $lv 'lvgl'
$conf = Join-Path $out 'conf'
New-Item -ItemType Directory -Force -Path $conf | Out-Null
$cfg = Get-Content (Join-Path $lv 'lv_conf.h') -Raw
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_MEM_SIZE\s+.*$', '#define LV_MEM_SIZE (64U * 1024U * 1024U)'
foreach ($n in @('LV_USE_FLEX','LV_USE_GRID','LV_USE_THEME_DEFAULT','LV_USE_THEME_SIMPLE','LV_USE_THEME_MONO','LV_TICK_CUSTOM','LV_USE_FS_STDIO','LV_USE_PNG','LV_USE_BMP','LV_USE_SJPG','LV_USE_GIF','LV_USE_QRCODE','LV_USE_FREETYPE','LV_USE_RLOTTIE','LV_USE_FFMPEG','LV_USE_ASSERT_MEM_INTEGRITY','LV_USE_ASSERT_OBJ','LV_USE_PERF_MONITOR','LV_USE_MEM_MONITOR','LV_USE_LOG')) {
    $cfg = $cfg -replace ('(?m)^\s*#define\s+' + $n + '\s+.*$'), ('#define ' + $n + ' 0')
}
Set-Content (Join-Path $conf 'lv_conf.h') $cfg -NoNewline

$lincs = @("-I$conf", "-I$lvgl", "-I$lvgl\src")
$lobj = Join-Path $out 'lvgl_obj'
New-Item -ItemType Directory -Force -Path $lobj | Out-Null
$lsrc = @()
foreach ($d in @("$lvgl\src\core","$lvgl\src\misc","$lvgl\src\hal","$lvgl\src\font","$lvgl\src\draw","$lvgl\src\draw\sw")) {
    $lsrc += Get-ChildItem $d -Filter *.c | Select-Object -ExpandProperty FullName
}
$lsrc += Join-Path $lvgl 'src\extra\lv_extra.c'
$lsrc += Join-Path $lvgl 'src\widgets\lv_label.c'
$i = 0; foreach ($s in $lsrc) { $i++; & gcc -O2 -w -DLV_CONF_INCLUDE_SIMPLE @lincs -c $s -o (Join-Path $lobj "lv_$i.o") 2>$null }
$lvObjs = Get-ChildItem $lobj -Filter *.o | Select-Object -ExpandProperty FullName

$gincs = @(
    "$repo\ESDBox_IPGUI\Include","$repo\ESDBox_IPGUI\base\inc","$repo\ESDBox_IPGUI\base\src",
    "$repo\ESDBox_IPGUI\core\misc","$repo\ESDBox_IPGUI\core\gfx",
    "$repo\ESDBox_IPGUI\core\composite","$repo\ESDBox_IPGUI\core\composite\blend_color",
    "$repo\ESDBox_IPGUI\core\composite\blend_gradient","$repo\ESDBox_IPGUI\core\composite\blend_image",
    "$repo\ESDBox_IPGUI\core\image","$repo\ESDBox_IPGUI\core\image\decoder",
    "$repo\ESDBox_IPGUI\core\image\decoder\png","$repo\ESDBox_IPGUI\al\hal",
    "$repo\ESDBox_IPGUI\al\vfs","$repo\ESDBox_IPGUI","$repo\ESDBox_IPGUI\charset","$repo\elNET\inc"
)
$gincFlags = @(); foreach ($p in $gincs) { $gincFlags += "-I$p" }
$gobj = Join-Path $out 'gfx_obj'
New-Item -ItemType Directory -Force -Path $gobj | Out-Null
$gsrc = @()
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\core\gfx" -Filter *.c | Where-Object { $_.Name -ne 'ftgrays.c' -and $_.Name -ne 'ipgui_blend_color.c' } | Select-Object -ExpandProperty FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\core\composite" -Recurse -Filter *.c | Where-Object { $_.FullName -notmatch 'blend_color' } | Select-Object -ExpandProperty FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\core\misc" -Filter *.c | Select-Object -ExpandProperty FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\base\src" -Filter *.c | Select-Object -ExpandProperty FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\al\hal" -Filter *.c | Select-Object -ExpandProperty FullName
$i = 0; $gobjs = @()
foreach ($s in $gsrc) { $i++; $o = Join-Path $gobj ("g_$i.o"); & gcc -O2 -w @gincFlags -c $s -o $o 2>$null; if ($LASTEXITCODE -eq 0) { $gobjs += $o } }
Write-Host "GFX objs: $($gobjs.Count)"

$headC = Join-Path $out 'blend_head.c'
$diskC = Join-Path $out 'blend_disk.c'
cd $repo; git show HEAD:ESDBox_IPGUI/core/composite/blend_color/ipgui_blend_color.c > $headC
Copy-Item "$repo\ESDBox_IPGUI\core\composite\blend_color\ipgui_blend_color.c" $diskC

& gcc -O2 -w @gincFlags -c $headC -o (Join-Path $out 'blend_head.o')
& gcc -O2 -w @gincFlags -c $diskC -o (Join-Path $out 'blend_disk.o')
Write-Host "blend_head.o and blend_disk.o compiled"

$exeHead = Join-Path $out 'cmp_head.exe'
$exeDisk = Join-Path $out 'cmp_disk.exe'
& gcc -O2 -w -DLV_CONF_INCLUDE_SIMPLE @lincs @gincFlags `
    (Join-Path $PSScriptRoot 'all_cmp.c') (Join-Path $out 'blend_head.o') @gobjs @lvObjs `
    -o $exeHead -lm 2>&1 | Out-Null
& gcc -O2 -w -DLV_CONF_INCLUDE_SIMPLE @lincs @gincFlags `
    (Join-Path $PSScriptRoot 'all_cmp.c') (Join-Path $out 'blend_disk.o') @gobjs @lvObjs `
    -o $exeDisk -lm 2>&1 | Out-Null
Write-Host "exe built"

function Run-It($exe) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $exe
    $psi.RedirectStandardOutput = $true
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $proc = [System.Diagnostics.Process]::Start($psi)
    try { $proc.PriorityClass = [System.Diagnostics.ProcessPriorityClass]::High } catch {}
    $t = $proc.StandardOutput.ReadToEnd()
    $proc.WaitForExit()
    return $t
}

$headText = Run-It $exeHead
$diskText = Run-It $exeDisk

function Parse-Text($t) {
    $m = @{}
    $t -split "`r?`n" | Where-Object { $_ -match '^line_' } | ForEach-Object {
        $p = $_ -split ','
        if ($p.Count -ge 3) { $m[$p[0]] = [double]$p[2] }
    }
    return $m
}

$h = Parse-Text $headText
$d = Parse-Text $diskText

Write-Host ""
Write-Host "======================================================"
Write-Host "  blend_color: HEAD-fast-opt vs disk-simplified (us)"
Write-Host "======================================================"
Write-Host ("{0,-25} {1,10} {2,10} {3,12}" -f "test(alpha=255)", "HEAD", "DISK", "DISK/HEAD")
Write-Host ("{0,-25} {1,10} {2,10} {3,12}" -f "--------", "----", "----", "--------")

$ratios = @()
foreach ($k in ($h.Keys | Where-Object { $_ -match ',255$' } | Sort-Object)) {
    if ($d.ContainsKey($k)) {
        $hh = [math]::Round($h[$k], 2)
        $dd = [math]::Round($d[$k], 2)
        $r = if ($hh -gt 0) { [math]::Round($dd / $hh, 2) } else { 0 }
        $ratios += $r
        $name = ($k -replace ',255$','')
        Write-Host ("{0,-25} {1,10} {2,10} {3,12}x" -f $name, $hh, $dd, $r)
    }
}

Write-Host ""
if ($ratios.Count -gt 0) {
    $avg = [math]::Round((($ratios | Measure-Object -Average).Average), 2)
    Write-Host "avg ratio (DISK/HEAD) = $avg  => HEAD fast version is about ${avg}x faster on average"
}
