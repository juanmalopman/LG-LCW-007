param (
    [switch]$Debug,
    [switch]$Release,[switch]$Clean,
    [switch]$CleanOnly,
    [switch]$Rebuild,[switch]$HeadersOnly,
    [switch]$Program
)

# --- Define the escape character for colors ---
$esc = [char]27

# --- Configuration Resolution ---
# Default to Debug if Release is not specified
$ConfigName = if ($Release) { "Release" } else { "Debug" }

# Map Actions
if ($Rebuild) { $Clean = $true }
if ($CleanOnly) { $Clean = $true }

# --- Path Setup ---
$BuildDir     = "build\$ConfigName"
$ObjDir       = "$BuildDir\obj"
$VendorObjDir = "$ObjDir\vendor"
$BinDir       = "bin\$ConfigName"

$FirmwareElf = "$BinDir\my_firmware.elf"
$FirmwareBin = "$BinDir\my_firmware.bin"
$FirmwareMap = "$BinDir\my_firmware.map"

# --- Realtek SDK Setup ---
# Unmodified files of Realtek's SDK, in the same folders as there
$VendorDir  = "vendor/realtek"
$VendorLibs = "$VendorDir/component/soc/realtek/8195a/misc/bsp/lib/common/GCC"
$RomSymbols = "$VendorDir/project/realtek_ameba1_va0_example/GCC-RELEASE"
$BootLoader = "$VendorDir/component/soc/realtek/8195a/misc/bsp/image/ram_1.r.bin"

$VendorIncludes = @(
    "project/realtek_ameba1_va0_example/inc",
    "component/soc/realtek/common/bsp",
    "component/os/freertos",
    "component/os/freertos/freertos_v8.1.2/Source/include",
    "component/os/os_dep/include",
    "component/soc/realtek/8195a/misc/os",
    "component/common/api",
    "component/common/api/platform",
    "component/common/mbed/hal",
    "component/common/mbed/hal_ext",
    "component/common/mbed/targets/hal/rtl8195a",
    "component/soc/realtek/8195a/cmsis",
    "component/soc/realtek/8195a/cmsis/device",
    "component/soc/realtek/8195a/fwlib",
    "component/soc/realtek/8195a/fwlib/rtl8195a",
    "component/soc/realtek/8195a/misc/rtl_std_lib/include",
    "component/common/drivers/wlan/realtek/include",
    "component/common/drivers/wlan/realtek/src/osdep"
) | ForEach-Object { "$VendorDir/$_" }

# Left over from the lights project, they can't compile for this chip.
# TODO: Delete them.
$SkippedSources = @("gpio.c", "i2c.c", "system_init.c")

# --- Helper Functions ---
function Check-Success($Step = "Build") {
    if ($LASTEXITCODE -ne 0) {
        Write-Host "$esc[91m$Step failed!$esc[0m"
        exit 1
    }
}

# An object is up to date if it's newer than its source, all the headers it includes and this script.
# The compiler lists those files in a .d file next to the object.
function Test-UpToDate($ObjectFile) {
    $DependencyFile = [IO.Path]::ChangeExtension($ObjectFile, ".d")
    if (-not (Test-Path $ObjectFile) -or -not (Test-Path $DependencyFile)) { return $false }

    # The content looks like "main.o: src\main.c include/rtt.h \", going on in the next line
    $List = (Get-Content $DependencyFile -Raw) -replace '\\\r?\n', ' ' -replace '^.*?:\s', ''
    $Files = @($List.Trim() -split '(?<!\\)\s+' | ForEach-Object { $_ -replace '\\ ', ' ' }) + $PSCommandPath

    $ObjTime = [IO.File]::GetLastWriteTime((Join-Path $PWD $ObjectFile))
    foreach ($File in $Files) {
        if (-not [IO.Path]::IsPathRooted($File)) { $File = Join-Path $PWD $File }
        if (-not [IO.File]::Exists($File) -or [IO.File]::GetLastWriteTime($File) -gt $ObjTime) { return $false }
    }
    return $true
}

# Runs J-Link Commander with a list of commands and returns what it prints (Assumes JLink.exe is in your system PATH)
function Invoke-JLink($Commands) {
    $JLinkScript = "$BinDir\flash.jlink"
    $Commands | Out-File -FilePath $JLinkScript -Encoding ASCII

    $JLinkArgs = @(
        "-device", "CORTEX-M3",
        "-if", "SWD",
        "-speed", "1000",
        "-NoGui", "1",
        "-ExitOnError", "1",
        "-CommanderScript", $JLinkScript
    )

    # We use '&' to tell PowerShell to invoke the command,
    # and we pipe the output to strip out the backspace (\x08) characters
    & JLink.exe @JLinkArgs 2>&1 | ForEach-Object { $_.ToString() -replace "[\x08]", "" }
}

# ==========================================
# 1. CLEANING
# ==========================================
if ($Clean) {
    Write-Host "$esc[94m[CLEANING]$esc[0m Removing $BuildDir..."
    if (Test-Path $BuildDir) { Remove-Item -Recurse -Force $BuildDir }
    if ($CleanOnly) {
        Write-Host "$esc[32mClean complete.$esc[0m"
        exit 0
    }
}

# Create preserved directories safely (won't wipe existing contents)
if (-not (Test-Path $VendorObjDir)) { New-Item -ItemType Directory -Path $VendorObjDir | Out-Null }
if (-not (Test-Path $BinDir)) { New-Item -ItemType Directory -Path $BinDir | Out-Null }

# ==========================================
# 2. LINKER SCRIPT DISCOVERY
# ==========================================
Write-Host "$esc[94m[CONFIG]$esc[0m Setup..."
$linkerFiles = Get-ChildItem -Path "ld" -Filter "*.ld"
if ($linkerFiles.Count -eq 0) { Write-Host "$esc[91mERROR:$esc[0m No .ld file found!"; exit 1 }
if ($linkerFiles.Count -gt 1) { Write-Host "$esc[91mERROR:$esc[0m Multiple .ld files found!"; exit 1 }
$LinkerScript = $linkerFiles.FullName

if (-not (Test-Path $VendorDir)) { Write-Host "$esc[91mERROR:$esc[0m $VendorDir is missing, see README.md!"; exit 1 }

# ==========================================
# 3. COMPILING
# ==========================================
Write-Host "$esc[94m[COMPILING]$esc[0m Configuration: $ConfigName"
$SourceFiles = Get-ChildItem -Path src -Include *.c, *.s, *.S -Recurse | Where-Object { $SkippedSources -notcontains $_.Name }
$ObjectFiles = @()

# Both my files and Realtek's need these. The Wi-Fi library was compiled with -fno-short-enums, so everything has to be
$TargetArgs = @(
    "-mcpu=cortex-m3",
    "-mthumb",
    "-fno-short-enums",
    "-ffunction-sections",
    "-fdata-sections",
    "-fdiagnostics-color=always",
    "-DM3",
    "-DCONFIG_PLATFORM_8195A",
    "-DGCC_ARMCM3",
    "-DF_CPU=166000000L"
)

foreach ($file in $SourceFiles) {
    $OutputFile = "$ObjDir\$($file.BaseName).o"
    $ObjectFiles += $OutputFile

    # --- Incremental Build Logic ---
    # Since we preserve the folder, only compile if something is newer than the object
    if (-not $Rebuild -and (Test-UpToDate $OutputFile)) {
        Write-Host "  $esc[90mSkipping $($file.Name) (up to date)$esc[0m"
        continue
    }

    Write-Host "  Compiling $($file.Name)..."

    $CompileArgs = $TargetArgs + @(
        "-I./include",
        "-I./secrets",
        "-Dbool=bool",    # Realtek's headers would redefine these two words, and C23 doesn't allow it
        "-Dasm=__asm__",
        "-Wunused"
    )
    foreach ($folder in $VendorIncludes) { $CompileArgs += @("-isystem", $folder) } # Like -I, but without warnings

    # Configuration specific flags
    if ($ConfigName -eq "Debug") {
        $CompileArgs += @("-O0", "-g3", "-DDEBUG")
    } else {
        $CompileArgs += @("-O2", "-DNDEBUG") # Release optimizations
    }

    # Headers Only vs Full Compile
    if ($HeadersOnly) {
        $CompileArgs += "-fsyntax-only"
    } else {
        $CompileArgs += @("-c", "-MD") # -MD writes the .d file
    }

    # Language enforcements
    if ($file.Extension -eq ".c") {
        $CompileArgs += @("-std=c23", "-x", "c")
    }

    # A relative path, so the .d files still work if the project is copied to another folder
    $CompileArgs += @("-o", $OutputFile, (Resolve-Path -Relative $file.FullName))

    arm-none-eabi-gcc @CompileArgs
    Check-Success
}

# If Headers Only was requested, we stop here.
if ($HeadersOnly) {
    Write-Host "$esc[32mSyntax check (Headers Only) complete.$esc[0m"
    exit 0
}

# --- Realtek SDK ---
# The flags are Realtek's own in both configurations (application.mk of the SDK), plus -fpermissive for this GCC version
$VendorArgs = $TargetArgs + @(
    "-Os",
    "-g2",
    "-std=gnu99",
    "-fpermissive",
    "-fsigned-char",
    "-fno-common",
    "-fomit-frame-pointer",
    "-w",
    "-include", "$VendorDir/component/common/api/platform/time64_gcc.h",
    "-c",
    "-MD"
)
foreach ($folder in $VendorIncludes) { $VendorArgs += "-I$folder" }
$VendorArgs += "-I./include" # For FreeRTOSConfig.h

$VendorUpToDate = $true
foreach ($file in Get-ChildItem -Path $VendorDir -Filter *.c -Recurse) {
    $OutputFile = "$VendorObjDir\$($file.BaseName).o"
    $ObjectFiles += $OutputFile

    if (-not $Rebuild -and (Test-UpToDate $OutputFile)) { continue }

    $VendorUpToDate = $false
    Write-Host "  Compiling Realtek's $($file.Name)..."
    arm-none-eabi-gcc @VendorArgs -o $OutputFile (Resolve-Path -Relative $file.FullName)
    Check-Success
}
if ($VendorUpToDate) { Write-Host "  $esc[90mSkipping Realtek's files (up to date)$esc[0m" }

# The boot loader comes as a plain binary. Wrapped in an object file, the linker can place it like everything else
$BootLoaderObject = "$VendorObjDir\boot_loader.o"
$ObjcopyArgs = @(
    "-I", "binary", "-O", "elf32-littlearm", "-B", "arm",
    "--rename-section", ".data=.loader.data,contents,alloc,load,readonly,data",
    $BootLoader, $BootLoaderObject
)
arm-none-eabi-objcopy @ObjcopyArgs
Check-Success
$ObjectFiles += $BootLoaderObject

# ==========================================
# 4. LINKING
# ==========================================
Write-Host "$esc[94m[LINKING]$esc[0m"

# Functions that Realtek's libraries expect to be replaced by the ones in gcc_wrap.c or in the chip's ROM.
# The last line are the ones that write the flash and the eFuses, replaced by the ones in wifi_stubs.c, which only log
$WrapArgs = @(
    "malloc", "free", "realloc", "_malloc_r", "_free_r", "_realloc_r", "localtime", "mktime",
    "rom_psk_CalcGTK", "rom_psk_CalcPTK", "aes_80211_encrypt", "aes_80211_decrypt",
    "flash_erase_sector", "flash_stream_write", "HALEFUSEOneByteWriteRAM"
) | ForEach-Object { "-Wl,-wrap,$_" }

$LinkArgs = @(
    "-mcpu=cortex-m3",
    "-mthumb",
    "--specs=nano.specs",
    "-Wl,-Map=$FirmwareMap,--cref",
    "-Wl,--gc-sections",
    "-Wl,--print-memory-usage",
    "-Wl,--no-warn-rwx-segments",     # Code and data share the RAM on purpose
    "-Wl,-n",                         # Without it, the ELF header would be loaded too, over the RAM of the chip's ROM code
    "-Wl,--no-enum-size-warning",
    "-Wl,--no-wchar-size-warning",
    "-nostartfiles",
    $WrapArgs,
    "-u", "InfraStart",               # Only the boot loader uses these four, so --gc-sections would throw everything away
    "-u", "gImage2EntryFun0",
    "-u", "RAM_IMG2_VALID_PATTEN",
    "-u", "main",
    "-L$RomSymbols",
    "-T", $LinkerScript,
    $ObjectFiles,
    "-L$VendorLibs",
    "-l_platform", "-l_wlan", "-l_rtlstd", "-lm", "-lc", "-lgcc",
    "-o", $FirmwareElf
)

arm-none-eabi-gcc @LinkArgs
Check-Success

# ==========================================
# 5. CREATING BINARY
# ==========================================
Write-Host "$esc[94m[CREATING BINARY]$esc[0m"
# Without the boot loader, so the file starts at 0x10006000
$ObjcopyArgs = @("-O", "binary", "--remove-section=.bootloader", $FirmwareElf, $FirmwareBin)
arm-none-eabi-objcopy @ObjcopyArgs
Check-Success

Write-Host "$esc[32mBuild successful! Output: $BinDir$esc[0m"

# ==========================================
# 6. PROGRAMMING (Loading into RAM)
# ==========================================
if ($Program) {
    Write-Host "$esc[94m[PROGRAMMING]$esc[0m Loading into the module's RAM via J-Link..."

    # 1. The module doesn't feed the J-Link's pin 1 (VTref), so the J-Link has to work with a fixed 3.3 V
    $Status = (Invoke-JLink @("ShowHWStatus", "q")) -join "`n"
    if ($Status -notmatch "VTref=(\d+)\.\d+V[^\r\n]*") {
        Write-Host "$esc[91mERROR:$esc[0m No answer from the J-Link. Check its USB cable and close other programs that use it."
        exit 1
    }
    if ([int]$Matches[1] -lt 3) {
        Write-Host "$esc[91mERROR:$esc[0m $($Matches[0]). Run 'VTREF 3300' in JLink.exe, then unplug the J-Link and plug it back in."
        exit 1
    }
    Write-Host "  $($Matches[0])"

    # 2. Dynamically generate the J-Link Commander script
    # J-Link commands prefer absolute paths with forward slashes
    $BinAbsPath  = (Get-Item $FirmwareBin).FullName -replace '\\', '/'
    $BootAbsPath = (Get-Item $BootLoader).FullName -replace '\\', '/'

    $LoadCommands = @(
        "connect",
        "h",
        "w4 0x40002800, 0x00000000",    # Watchdog off (rtl8195a_wdt.h), or LG's firmware would have it restart the chip
        "r",
        "r",                            # Twice: if the J-Link couldn't halt the CPU before, the first reset only reaches the CPU and not the rest of the chip
        "w4 0x40002800, 0x00000000",
        "h",                            # Shows where the CPU waits now. PC = 00000100 is its first instruction
        "w1 0x40000216, 0x00",          # REG_SOC_HCI_COM_FUNC_EN (rtl8195a_peri_on.h), bit 16 = 0: Wi-Fi hardware off, so it can't write to the RAM

        # Same registers and values as in Realtek's rtl_gdb_ramdebug_jlink.txt, except for the SDRAM ones
        "w4 0x40000014, 0x00000021",    # REG_SYS_CLK_CTRL1 (rtl8195a_sys_on.h). The rest are in rtl8195a_peri_on.h
        "w4 0x40000304, 0x1FC00002",    # REG_PESOC_SOC_CTRL
        "w4 0x40000250, 0x00000400",    # REG_PESOC_CLK_SEL
        "w4 0x40000340, 0x00000000",    # REG_GPIO_PULL_CTRL4
        "w4 0x40000230, 0x0000DCC4",    # REG_PESOC_CLK_CTRL
        "w4 0x40000210, 0x00011117",    # REG_SOC_FUNC_EN
        "w4 0x40000210, 0x00011157",
        "w4 0x400002C0, 0x00110011",    # REG_CPU_PERIPHERAL_CTRL
        "w4 0x40000320, 0xFFFFFFFF",    # REG_GPIO_SHTDN_CTRL

        # Not the .elf: the J-Link skips the filler bytes between its sections, and verifybin would stop at the first one
        "loadfile $BootAbsPath 0x10000BC8 noreset",
        "loadfile $BinAbsPath 0x10006000 noreset",
        "verifybin $BootAbsPath, 0x10000BC8",
        "verifybin $BinAbsPath, 0x10006000",

        "w4 0x40000210, 0x08011157",    # REG_SOC_FUNC_EN, bit 27 = 1: start from RAM
        "g",
        "q"                             # Quits so the script doesn't hang
    )

    # 3. Execute J-Link
    Write-Host "  Executing J-Link Commander..."
    Invoke-JLink $LoadCommands

    # JLink.exe sets $LASTEXITCODE to 0 on success, so our helper function works perfectly
    Check-Success "Programming"

    Write-Host "$esc[32mProgramming successful!$esc[0m The firmware runs until the module loses its supply, then LG's comes back."
}
