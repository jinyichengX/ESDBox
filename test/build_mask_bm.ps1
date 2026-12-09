# Build rrect mask benchmark - exactly mirrors build.ps1
$ErrorActionPreference = 'Continue'
$test = $PSScriptRoot
$repo = Split-Path -Parent $test
$lv   = Join-Path $repo 'lvgl_simulator\lv_port_pc_eclipse-release-v8.3'
$lvgl = Join-Path $lv 'lvgl'
$out  = Join-Path $test 'build_mask'
$conf = Join-Path $out 'conf'
$gobj = Join-Path $out 'gfx_obj'
$lobj = Join-Path $out 'lvgl_obj'
New-Item -ItemType Directory -Force -Path $out, $conf, $gobj, $lobj | Out-Null

# 1. copy lv_conf.h - exactly as build.ps1
$cfg = Get-Content (Join-Path $lv 'lv_conf.h') -Raw
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_MEM_SIZE\s+.*$', '#define LV_MEM_SIZE (8U * 1024U * 1024U)'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_FLEX\s+1\s*$', '#define LV_USE_FLEX 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_GRID\s+1\s*$', '#define LV_USE_GRID 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_THEME_DEFAULT\s+1\s*$', '#define LV_USE_THEME_DEFAULT 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_THEME_SIMPLE\s+1\s*$', '#define LV_USE_THEME_SIMPLE 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_THEME_MONO\s+1\s*$', '#define LV_USE_THEME_MONO 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_TICK_CUSTOM\s+.*$', '#define LV_TICK_CUSTOM 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_FS_STDIO\s+.*$', '#define LV_USE_FS_STDIO 0'
foreach ($n in @('LV_USE_PNG','LV_USE_BMP','LV_USE_SJPG','LV_USE_GIF','LV_USE_QRCODE','LV_USE_FREETYPE','LV_USE_RLOTTIE','LV_USE_FFMPEG')) {
    $cfg = $cfg -replace ('(?m)^\s*#define\s+' + $n + '\s+.*$'), ('#define ' + $n + ' 0')
}
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_ASSERT_MEM_INTEGRITY\s+.*$', '#define LV_USE_ASSERT_MEM_INTEGRITY 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_ASSERT_OBJ\s+.*$', '#define LV_USE_ASSERT_OBJ 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_PERF_MONITOR\s+.*$', '#define LV_USE_PERF_MONITOR 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_MEM_MONITOR\s+.*$', '#define LV_USE_MEM_MONITOR 0'
$cfg = $cfg -replace '(?m)^\s*#define\s+LV_USE_LOG\s+.*$', '#define LV_USE_LOG 0'
Set-Content (Join-Path $conf 'lv_conf.h') $cfg -NoNewline

# 2. build LVGL - exactly as build.ps1, just copy its lvgl_obj
$lincs = @("-I$conf", "-I$lvgl", "-I$lvgl\src")
$ldirs = @(
    "$lvgl\src\core",
    "$lvgl\src\misc",
    "$lvgl\src\hal",
    "$lvgl\src\font",
    "$lvgl\src\draw",
    "$lvgl\src\draw\sw",
    "$lvgl\src\extra",
    "$lvgl\src\widgets"
)
$lsrc = @()
foreach ($d in $ldirs) { $lsrc += Get-ChildItem $d -Filter *.c | Select-Object -ExpandProperty FullName }
$i = 0
foreach ($s in $lsrc) {
    $i++
    $o = Join-Path $lobj ("lv_{0}.o" -f $i)
    & gcc -O2 -w -DLV_CONF_INCLUDE_SIMPLE @lincs -c $s -o $o 2>$null
}
Write-Host "LVGL compiled ($i files)"

# 3. build GFX - exactly as build.ps1
$gincs = @(
    "$repo\ESDBox_IPGUI\Include",
    "$repo\ESDBox_IPGUI\base\inc",
    "$repo\ESDBox_IPGUI\base\src",
    "$repo\ESDBox_IPGUI\core\misc",
    "$repo\ESDBox_IPGUI\core\gfx",
    "$repo\ESDBox_IPGUI\core\composite",
    "$repo\ESDBox_IPGUI\core\composite\blend_color",
    "$repo\ESDBox_IPGUI\core\composite\blend_gradient",
    "$repo\ESDBox_IPGUI\core\composite\blend_image",
    "$repo\ESDBox_IPGUI\core\image",
    "$repo\ESDBox_IPGUI\core\image\decoder",
    "$repo\ESDBox_IPGUI\core\image\decoder\png",
    "$repo\ESDBox_IPGUI\al\hal",
    "$repo\ESDBox_IPGUI\al\vfs",
    "$repo\ESDBox_IPGUI",
    "$repo\ESDBox_IPGUI\charset",
    "$repo\elNET\inc"
)
$gincFlags = @()
foreach ($p in $gincs) { $gincFlags += "-I$p" }

$gsrc = @()
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\core\gfx" -Filter *.c | Where-Object { $_.Name -ne 'ftgrays.c' } | Select-Object -ExpandProperty FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\core\composite" -Recurse -Filter *.c | Select-Object -ExpandProperty FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\core\misc" -Filter *.c | Select-Object -ExpandProperty FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\base\src" -Filter *.c | Select-Object -ExpandProperty FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\al\hal" -Filter *.c | Select-Object -ExpandProperty FullName
$gobjs = @()
foreach ($s in $gsrc) {
    $o = Join-Path $gobj ("g_{0}.o" -f $gobjs.Count)
    & gcc -O2 -w @gincFlags -c $s -o $o 2>$null
    if ($LASTEXITCODE -eq 0) { $gobjs += $o }
}
Write-Host "GFX compiled: $($gobjs.Count)"

$lib = Join-Path $out 'libbase.a'
if (Test-Path $lib) { Remove-Item $lib }
& ar rcs $lib @gobjs

# 4. link - exactly as build.ps1 (no ipgui_core needed!)
$exe = Join-Path $out 'mask_bm.exe'
$lvObjs = Get-ChildItem $lobj -Filter *.o | Select-Object -ExpandProperty FullName
& gcc -O2 -w -DLV_CONF_INCLUDE_SIMPLE @lincs @gincFlags (Join-Path $test 'mask_bm.c') $lib @lvObjs -o $exe -lm
if ($LASTEXITCODE -ne 0) { Write-Host "link FAILED"; exit 1 }
Write-Host "built: $exe"

# 5. run
Write-Host "`n========== RUN =========="
& $exe 2>&1 | Out-String -Width 200
