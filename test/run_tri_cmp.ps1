# Triangle comparison: gfx vs local LVGL 8.3.11 (reuses build.ps1 outputs)
$ErrorActionPreference = 'Continue'
$test = $PSScriptRoot
$repo = Split-Path -Parent $test
$lv   = Join-Path $repo 'lvgl_simulator\lv_port_pc_eclipse-release-v8.3'
$lvgl = Join-Path $lv 'lvgl'
$out  = Join-Path $test 'build'
$confpng = Join-Path $out 'conf_png'
$lobj = Join-Path $out 'lvgl_obj'

New-Item -ItemType Directory -Force -Path (Join-Path $test 'images\tri') | Out-Null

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
$lincs = @("-I$confpng", "-I$lvgl", "-I$lvgl\src", "-I$lvgl\src\extra\libs\png")

$exe = Join-Path $out 'tri_cmp.exe'
$dlo = Join-Path $out 'draw_line.o'
$lib = Join-Path $out 'libbase.a'
$lodo = Join-Path $out 'lodepng.o'
if (!(Test-Path $lib)) { throw "libbase.a not found. Run build.ps1 first." }
if (!(Test-Path $dlo)) { throw "draw_line.o not found. Run build.ps1 first." }

# Recompile current triangle + halfplane sources so the link does not pick stale libbase.a members
& gcc -O2 -w @gincFlags -c "$repo\ESDBox_IPGUI\core\gfx\ipgui_draw_triangle.c" -o "$out\tri_cur.o" 2>$null
if ($LASTEXITCODE -ne 0) { throw "compile current triangle failed" }
& gcc -O2 -w @gincFlags -c "$repo\ESDBox_IPGUI\core\gfx\ipgui_edge_halfplane_mask.c" -o "$out\halfplane_cur.o" 2>$null
if ($LASTEXITCODE -ne 0) { throw "compile current halfplane failed" }

$lvObjs = Get-ChildItem $lobj -Filter *.o | Select-Object -ExpandProperty FullName
& gcc -O2 -w -DLV_CONF_INCLUDE_SIMPLE -DLV_USE_PNG=1 @lincs @gincFlags (Join-Path $test 'tri_cmp.c') "$out\tri_cur.o" "$out\halfplane_cur.o" $dlo $lib $lodo @lvObjs -o $exe -lm
if ($LASTEXITCODE -ne 0) { throw "link tri_cmp failed" }
Write-Host "built: $exe"

$rows = @()
for ($r = 0; $r -lt 5; $r++) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $exe
    $psi.RedirectStandardOutput = $true
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $proc = [System.Diagnostics.Process]::Start($psi)
    try { $proc.PriorityClass = [System.Diagnostics.ProcessPriorityClass]::High } catch {}
    $text = $proc.StandardOutput.ReadToEnd()
    $proc.WaitForExit()

    $text -split "`r?`n" | Where-Object { $_ -match '^\w' -and $_ -notmatch '^case' } | ForEach-Object {
        $p = $_ -split ','
        $rows += [pscustomobject]@{ case = $p[0]; opa = [int]$p[1]; g = [double]$p[2]; l = [double]$p[3] }
    }
}
$avg = $rows | Group-Object case,opa | ForEach-Object {
    $g = $_.Group
    $ga = ($g | Measure-Object -Property g -Average).Average
    $la = ($g | Measure-Object -Property l -Average).Average
    [pscustomobject]@{
        case = $g[0].case
        opa  = $g[0].opa
        gfx  = [math]::Round($ga, 2)
        lvgl = [math]::Round($la, 2)
        ratio = [math]::Round($ga / $la, 2)
    }
}
$res = Join-Path $test 'results_tri.csv'
$avg | ForEach-Object { "{0},{1},{2},{3},{4}" -f $_.case, $_.opa, $_.gfx, $_.lvgl, $_.ratio } | Set-Content $res
$avg | Sort-Object opa -Descending | Format-Table -AutoSize | Out-String | Write-Host
Write-Host "results: $res"
