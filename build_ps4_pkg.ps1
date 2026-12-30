$ErrorActionPreference = "Stop"

$projRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$originDir = Split-Path -Parent $projRoot
$oo = Join-Path $projRoot ".toolchain\OpenOrbis\PS4Toolchain"
$env:OO_PS4_TOOLCHAIN = $oo
$env:DOTNET_ROLL_FORWARD = "Major"
$ooBin = Join-Path $oo "bin\windows"

# Locate clang++ and ld.lld (portable or system LLVM)
$llvmCandidates = @(
    (Join-Path $projRoot ".toolchain\llvm\bin"),
    "C:\Program Files\LLVM\bin"
)
$llvmBin = $null
foreach ($c in $llvmCandidates) {
    if ((Test-Path (Join-Path $c "clang++.exe")) -and (Test-Path (Join-Path $c "ld.lld.exe"))) {
        $llvmBin = $c
        break
    }
}
if (-not $llvmBin) {
    throw "clang++.exe and ld.lld.exe not found in .toolchain\llvm\bin or C:\Program Files\LLVM\bin"
}

$clangxx = Join-Path $llvmBin "clang++.exe"
$lld = Join-Path $llvmBin "ld.lld.exe"
$createFself = Join-Path $ooBin "create-fself.exe"
$createGp4 = Join-Path $ooBin "create-gp4.exe"
$pkgTool = Join-Path $ooBin "PkgTool.Core.exe"

Write-Host "Using LLVM: $llvmBin"
Write-Host "Using OpenOrbis: $oo"

$objDir = Join-Path $projRoot "build\obj"
$pkgDir = Join-Path $projRoot "build\pkg"
New-Item -ItemType Directory -Force -Path $objDir, "$pkgDir\sce_sys\about", "$pkgDir\sce_module" | Out-Null

# 1. Compile all C++ sources for PS4 (x86_64-pc-freebsd12-elf)
$srcFiles = Get-ChildItem (Join-Path $projRoot "src") -Filter "*.cpp"
$objFiles = @()
foreach ($f in $srcFiles) {
    $outObj = Join-Path $objDir ($f.BaseName + ".o")
    Write-Host "Compiling $($f.Name)..."
    & $clangxx --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -D__ORBIS__ -O2 -std=c++17 `
        "-I$oo\include" "-I$oo\include\c++\v1" -c -o $outObj $f.FullName
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed for $($f.Name)" }
    $objFiles += $outObj
}

# 2. Link ELF
$elfPath = Join-Path $projRoot "build\granny.elf"
$oelfPath = Join-Path $projRoot "build\granny.oelf"
$ebootPath = Join-Path $pkgDir "eboot.bin"
Write-Host "Linking $elfPath..."
$linkArgs = @(
    "-m", "elf_x86_64", "-pie",
    "--script", "$oo\link.x",
    "--eh-frame-hdr",
    "-o", $elfPath,
    "-L$oo\lib",
    "-lc", "-lkernel", "-lc++",
    "-lSceVideoOut", "-lScePad", "-lSceUserService", "-lSceSysmodule",
    "$oo\lib\crt1.o"
) + $objFiles
& $lld @linkArgs
if ($LASTEXITCODE -ne 0) { throw "Linking failed" }

# 3. Create PS4 FSELF (eboot.bin)
Write-Host "Creating eboot.bin..."
& $createFself -in $elfPath --out $oelfPath --eboot $ebootPath --paid 0x3800000000000011
if ($LASTEXITCODE -ne 0) { throw "create-fself failed" }

# 4. Stage sce_sys & sce_module assets (including icon0.png & pic1.png!)
$sampleDir = Join-Path $oo "samples\hello_world"
$rightSprx = Get-ChildItem $sampleDir -Recurse -Filter "right.sprx" -ErrorAction SilentlyContinue | Select-Object -First 1
if ($rightSprx) { Copy-Item $rightSprx.FullName "$pkgDir\sce_sys\about\right.sprx" -Force }

$sampleModules = Get-ChildItem $sampleDir -Recurse -Filter "*.prx" -ErrorAction SilentlyContinue
foreach ($m in $sampleModules) {
    Copy-Item $m.FullName (Join-Path "$pkgDir\sce_module" $m.Name) -Force
}

$artDir = Join-Path $originDir "Granny-PS4-PrePort\Granny-Decompiled-master\Granny-Decompiled-master\Assets\PS4Assets"
Copy-Item (Join-Path $artDir "icon0.png") "$pkgDir\sce_sys\icon0.png" -Force
Copy-Item (Join-Path $artDir "pic1.png")  "$pkgDir\sce_sys\pic1.png"  -Force

# 5. Generate param.sfo for "Granny: PS4 Remake"
$PKG_TITLE = "Granny: PS4 Remake"
$PKG_VERSION = "01.00"
$PKG_TITLE_ID = "GRNY00001"
$PKG_CONTENT_ID = "IV0000-GRNY00001_00-GRANNYPS4REMAKE0"

Push-Location $pkgDir
try {
    & $pkgTool sfo_new sce_sys/param.sfo
    & $pkgTool sfo_setentry sce_sys/param.sfo APP_TYPE --type Integer --maxsize 4 --value 1
    & $pkgTool sfo_setentry sce_sys/param.sfo APP_VER --type Utf8 --maxsize 8 --value $PKG_VERSION
    & $pkgTool sfo_setentry sce_sys/param.sfo ATTRIBUTE --type Integer --maxsize 4 --value 0
    & $pkgTool sfo_setentry sce_sys/param.sfo CATEGORY --type Utf8 --maxsize 4 --value "gd"
    & $pkgTool sfo_setentry sce_sys/param.sfo CONTENT_ID --type Utf8 --maxsize 48 --value $PKG_CONTENT_ID
    & $pkgTool sfo_setentry sce_sys/param.sfo DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
    & $pkgTool sfo_setentry sce_sys/param.sfo SYSTEM_VER --type Integer --maxsize 4 --value 0
    & $pkgTool sfo_setentry sce_sys/param.sfo TITLE --type Utf8 --maxsize 128 --value $PKG_TITLE
    & $pkgTool sfo_setentry sce_sys/param.sfo TITLE_ID --type Utf8 --maxsize 12 --value $PKG_TITLE_ID
    & $pkgTool sfo_setentry sce_sys/param.sfo VERSION --type Utf8 --maxsize 8 --value $PKG_VERSION

    # Collect all staged files for gp4
    $gp4Files = @("eboot.bin", "sce_sys/param.sfo", "sce_sys/icon0.png", "sce_sys/pic1.png")
    if (Test-Path "sce_sys/about/right.sprx") { $gp4Files += "sce_sys/about/right.sprx" }
    foreach ($mod in (Get-ChildItem "sce_module" -File -ErrorAction SilentlyContinue)) {
        $gp4Files += "sce_module/$($mod.Name)"
    }
    $fileList = $gp4Files -join " "

    Write-Host "Creating pkg.gp4..."
    & $createGp4 -out pkg.gp4 "--content-id=$PKG_CONTENT_ID" --files $fileList
    if ($LASTEXITCODE -ne 0) { throw "create-gp4 failed" }

    Write-Host "Building PS4 .pkg..."
    & $pkgTool pkg_build pkg.gp4 .
    if ($LASTEXITCODE -ne 0) { throw "pkg_build failed" }

    $builtPkg = Get-ChildItem "." -Filter "*.pkg" | Select-Object -First 1
    if (-not $builtPkg) { throw "No .pkg output produced!" }

    $finalPkg = Join-Path $originDir "Granny_PS4_Remake.pkg"
    Copy-Item $builtPkg.FullName $finalPkg -Force
    Write-Host "SUCCESS! PS4 Package created at: $finalPkg ($([math]::Round((Get-Item $finalPkg).Length/1MB, 2)) MB)"
} finally {
    Pop-Location
}
