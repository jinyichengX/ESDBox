# Build pixel-equivalence harness: working tree vs commit 78347c9 (HEAD~10)
$ErrorActionPreference = 'Continue'
$test = $PSScriptRoot
$repo = Split-Path -Parent $test
$base = Join-Path $test 'build_equiv'
$oldRoot = Join-Path $env:TEMP 'esd_eq_78347c9'
$oldZip = Join-Path $env:TEMP 'esd_eq_78347c9.zip'
Remove-Item -Recurse -Force $base, $oldRoot -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $base, $oldRoot | Out-Null
New-Item -ItemType Directory -Force (Join-Path $base 'old_obj'), (Join-Path $base 'new_obj') | Out-Null

git -C $repo archive --format=zip -o $oldZip 78347c9 ESDBox_IPGUI elNET
Expand-Archive -Path $oldZip -DestinationPath $oldRoot -Force

function Build-Tree($root, $objDir, $exe, $tag) {
    $incs = @(
        "$root\ESDBox_IPGUI\Include", "$root\ESDBox_IPGUI\base\inc", "$root\ESDBox_IPGUI\base\src",
        "$root\ESDBox_IPGUI\core\misc", "$root\ESDBox_IPGUI\core\gfx",
        "$root\ESDBox_IPGUI\core\composite", "$root\ESDBox_IPGUI\core\composite\blend_color",
        "$root\ESDBox_IPGUI\core\composite\blend_gradient", "$root\ESDBox_IPGUI\core\composite\blend_image",
        "$root\ESDBox_IPGUI\core\image", "$root\ESDBox_IPGUI\core\image\decoder",
        "$root\ESDBox_IPGUI\core\image\decoder\png", "$root\ESDBox_IPGUI\al\hal",
        "$root\ESDBox_IPGUI\al\vfs", "$root\ESDBox_IPGUI", "$root\ESDBox_IPGUI\charset", "$root\elNET\inc"
    )
    $incFlags = @(); foreach ($p in $incs) { $incFlags += "-I$p" }

    $src = @()
    $src += Get-ChildItem "$root\ESDBox_IPGUI\core\gfx" -Filter *.c | Where-Object { $_.Name -ne 'ftgrays.c' } | Select-Object -ExpandProperty FullName
    $src += Get-ChildItem "$root\ESDBox_IPGUI\core\composite" -Recurse -Filter *.c | Select-Object -ExpandProperty FullName
    $src += Get-ChildItem "$root\ESDBox_IPGUI\core\misc" -Filter *.c | Select-Object -ExpandProperty FullName
    $src += Get-ChildItem "$root\ESDBox_IPGUI\base\src" -Filter *.c | Select-Object -ExpandProperty FullName
    $src += Get-ChildItem "$root\ESDBox_IPGUI\al\hal" -Filter *.c | Select-Object -ExpandProperty FullName

    $objs = @()
    $i = 0
    foreach ($s in $src) {
        $i++
        $o = Join-Path $objDir ("o_$i.o")
        & gcc -O2 -w @incFlags -c $s -o $o 2>$null
        if ($LASTEXITCODE -eq 0) { $objs += $o } else { Write-Host "  [$tag] skip $s" }
    }
    $testObj = Join-Path $objDir 'pixel_equiv.o'
    & gcc -O2 -w @incFlags -c (Join-Path $test 'pixel_equiv.c') -o $testObj
    if ($LASTEXITCODE -ne 0) { throw "$tag pixel_equiv compile failed" }
    & gcc -O2 $testObj @objs -o $exe -lm
    if ($LASTEXITCODE -ne 0) { throw "$tag link failed" }
    Write-Host "$tag objs=$($objs.Count) exe=$exe"
}

Build-Tree $oldRoot (Join-Path $base 'old_obj') (Join-Path $base 'equiv_old.exe') 'OLD'
Build-Tree $repo    (Join-Path $base 'new_obj') (Join-Path $base 'equiv_new.exe') 'NEW'
