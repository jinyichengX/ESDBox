# 编译 gfx 并链接 blend_verify（不需要 lvgl）
$ErrorActionPreference = 'Continue'
$test = $PSScriptRoot
$repo = Split-Path -Parent $test
$out  = Join-Path $test 'build_verify'
$gobj = Join-Path $out 'gfx_obj'
New-Item -ItemType Directory -Force -Path $out, $gobj | Out-Null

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
$gincFlags = @(); foreach ($p in $gincs) { $gincFlags += "-I$p" }

$gsrc = @()
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\core\gfx" -Filter *.c | Where-Object { $_.Name -ne 'ftgrays.c' } | ForEach-Object FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\core\composite" -Recurse -Filter *.c | ForEach-Object FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\core\misc" -Filter *.c | ForEach-Object FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\base\src" -Filter *.c | ForEach-Object FullName
$gsrc += Get-ChildItem "$repo\ESDBox_IPGUI\al\hal" -Filter *.c | ForEach-Object FullName

$gobjs = @(); $i = 0
foreach ($s in $gsrc) {
    $o = Join-Path $gobj ("g_{0}.o" -f $i); $i++
    & gcc -O2 -w @gincFlags -c $s -o $o 2>$null
    if ($LASTEXITCODE -eq 0) { $gobjs += $o }
}
Write-Host "GFX compiled: $($gobjs.Count)"
$lib = Join-Path $out 'libbase.a'
if (Test-Path $lib) { Remove-Item $lib }
& ar rcs $lib @gobjs

$exe = Join-Path $out 'blend_verify.exe'
& gcc -O2 -w @gincFlags (Join-Path $test 'blend_verify.c') $lib -o $exe -lm
if ($LASTEXITCODE -ne 0) { Write-Host "link FAILED"; exit 1 }
Write-Host "built: $exe"
& $exe
