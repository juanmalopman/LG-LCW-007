param (
    [switch]$Debug,
    [switch]$Release,[switch]$Clean,
    [switch]$CleanOnly,
    [switch]$Rebuild,[switch]$HeadersOnly,
    [switch]$Program,
    [switch]$CheckFlash,
    [switch]$Install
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

# The firmware as it goes into the flash, the program that writes it there and what that program finds
$FlashImage  = "$BinDir\my_firmware_flash.bin"
$WriterElf   = "$BinDir\flash_writer.elf"
$WriterBin   = "$BinDir\flash_writer.bin"
$WriterMap   = "$BinDir\flash_writer.map"
$FlashReport = "$BinDir\flash_report.bin"

# --- Realtek SDK Setup ---
# Unmodified files of Realtek's SDK, in the same folders as there
$VendorDir  = "vendor/realtek"
$VendorLibs = "$VendorDir/component/soc/realtek/8195a/misc/bsp/lib/common/GCC"
$RomSymbols = "$VendorDir/project/realtek_ameba1_va0_example/GCC-RELEASE"
$BootLoader = "$VendorDir/component/soc/realtek/8195a/misc/bsp/image/ram_1.r.bin"      # For starting from RAM
$FlashBootLoader = "$VendorDir/component/soc/realtek/8195a/misc/bsp/image/ram_1.p.bin" # The same one for the flash, with 32 more bytes in front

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

# Wraps a file in an object file, so the linker can place it like everything else.
# In C it's an array with the name of $Symbol, and "${Symbol}_end" is the first address after it
function Convert-ToObject($File, $ObjectFile, $Section, $Symbol) {
    $LongName = "_binary_" + ($File -replace '[^A-Za-z0-9]', '_') # What objcopy calls it
    $ObjcopyArgs = @(
        "-I", "binary", "-O", "elf32-littlearm", "-B", "arm",
        "--rename-section", ".data=$Section,contents,alloc,load,readonly,data",
        "--redefine-sym", "${LongName}_start=$Symbol",
        "--redefine-sym", "${LongName}_end=${Symbol}_end",
        $File, $ObjectFile
    )
    arm-none-eabi-objcopy @ObjcopyArgs
    Check-Success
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

# J-Link commands prefer absolute paths with forward slashes
function Get-JLinkPath($File) { (Join-Path $PWD $File) -replace '\\', '/' }

# The module doesn't feed the J-Link's pin 1 (VTref), so the J-Link has to work with a fixed 3.3 V
function Check-JLinkVoltage {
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
}

# J-Link commands that stop whatever the chip is running and reset it
$ResetCommands = @(
    "connect",
    "h",
    "w4 0x40002800, 0x00000000",    # Watchdog off (rtl8195a_wdt.h). The firmware uses it, and it would restart the chip while the CPU is stopped
    "r",
    "r",                            # Twice: if the J-Link couldn't halt the CPU before, the first reset only reaches the CPU and not the rest of the chip
    "w4 0x40002800, 0x00000000",
    "h"                             # Shows where the CPU waits now. PC = 00000100 is its first instruction
)

# J-Link commands that load a program into the module's RAM, check it and start it. $LastCommands run right before the start
function Get-LoadCommands($Binary, $LastCommands = @()) {
    $BinAbsPath  = Get-JLinkPath $Binary
    $BootAbsPath = Get-JLinkPath $BootLoader

    $ResetCommands + @(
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
        "verifybin $BinAbsPath, 0x10006000"
    ) + $LastCommands + @(
        "w4 0x40000210, 0x08011157",    # REG_SOC_FUNC_EN, bit 27 = 1: start from RAM
        "g"
    )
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
$SourceFiles = Get-ChildItem -Path src -Include *.c, *.s, *.S -Recurse
$ObjectFiles = @()
$VendorObjectFiles = @()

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
    if ($file.Name -ne "flash_writer.c") { $ObjectFiles += $OutputFile } # That one is a program of its own, see part 7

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
    $VendorObjectFiles += $OutputFile

    if (-not $Rebuild -and (Test-UpToDate $OutputFile)) { continue }

    $VendorUpToDate = $false
    Write-Host "  Compiling Realtek's $($file.Name)..."
    arm-none-eabi-gcc @VendorArgs -o $OutputFile (Resolve-Path -Relative $file.FullName)
    Check-Success
}
if ($VendorUpToDate) { Write-Host "  $esc[90mSkipping Realtek's files (up to date)$esc[0m" }

# The boot loader comes as a plain binary
$BootLoaderObject = "$VendorObjDir\boot_loader.o"
Convert-ToObject $BootLoader $BootLoaderObject ".loader.data" "ram_boot_loader"
$VendorObjectFiles += $BootLoaderObject

# ==========================================
# 4. LINKING
# ==========================================
Write-Host "$esc[94m[LINKING]$esc[0m"

# Functions that Realtek's libraries expect to be replaced by the ones in gcc_wrap.c or in the chip's ROM
$WrapArgs = @(
    "malloc", "free", "realloc", "_malloc_r", "_free_r", "_realloc_r", "localtime", "mktime",
    "rom_psk_CalcGTK", "rom_psk_CalcPTK", "aes_80211_encrypt", "aes_80211_decrypt"
) | ForEach-Object { "-Wl,-wrap,$_" }

# The functions that write the flash and the eFuses. In the firmware, the ones in wifi_stubs.c replace them, which only log
$BlockEFuseArgs = @("-Wl,-wrap,HALEFUSEOneByteWriteRAM")
$BlockFlashArgs = @("-Wl,-wrap,flash_erase_sector", "-Wl,-wrap,flash_stream_write")

$LinkArgs = @(
    "-mcpu=cortex-m3",
    "-mthumb",
    "--specs=nano.specs",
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
    "-T", $LinkerScript
)
$LibraryArgs = @("-L$VendorLibs", "-l_platform", "-l_wlan", "-l_rtlstd", "-lm", "-lc", "-lgcc") # The linker wants them after the objects

arm-none-eabi-gcc @LinkArgs @BlockEFuseArgs @BlockFlashArgs "-Wl,-Map=$FirmwareMap,--cref" @ObjectFiles @VendorObjectFiles @LibraryArgs -o $FirmwareElf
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
    Check-JLinkVoltage

    Write-Host "  Executing J-Link Commander..."
    Invoke-JLink ((Get-LoadCommands $FirmwareBin) + "q") # Quits so the script doesn't hang

    # JLink.exe sets $LASTEXITCODE to 0 on success, so our helper function works perfectly
    Check-Success "Programming"

    Write-Host "$esc[32mProgramming successful!$esc[0m The firmware runs until the module loses its supply, then the one in the flash comes back."
}

# ==========================================
# 7. FLASH
# ==========================================
if ($CheckFlash -or $Install) {
    # 1. The firmware as the boot loader wants to find it at 0xB000: size, address in the RAM, these 8 letters and my_firmware.bin.
    # Behind it, the boot loader looks for one more part. 16 bytes like in an erased flash tell it that there's none
    $Firmware = [IO.File]::ReadAllBytes((Join-Path $PWD $FirmwareBin))
    $Image = [BitConverter]::GetBytes([uint32]$Firmware.Length) + [BitConverter]::GetBytes([uint32]0x10006000) +
        [Text.Encoding]::ASCII.GetBytes("81958711") + $Firmware + (,[byte]0xFF * 16)
    [IO.File]::WriteAllBytes((Join-Path $PWD $FlashImage), [byte[]]$Image)

    # 2. src/flash_writer.c, a small program that runs in the module's RAM. The J-Link doesn't know this chip's flash, so it can't write it by itself
    Write-Host "$esc[94m[LINKING]$esc[0m The program for the flash, with the firmware and the boot loader inside"
    Convert-ToObject $FlashBootLoader "$ObjDir\flash_boot_loader.o" ".rodata.boot_loader" "boot_loader"
    Convert-ToObject $FlashImage "$ObjDir\flash_firmware.o" ".rodata.firmware" "firmware"
    $WriterObjectFiles = @("$ObjDir\flash_writer.o", "$ObjDir\flash_boot_loader.o", "$ObjDir\flash_firmware.o") + $VendorObjectFiles

    # It has nothing to replace the function that writes the eFuses with, so it wouldn't link if anything in it called that one
    arm-none-eabi-gcc @LinkArgs @BlockEFuseArgs "-Wl,-Map=$WriterMap,--cref" @WriterObjectFiles @LibraryArgs -o $WriterElf
    Check-Success
    arm-none-eabi-objcopy -O binary --remove-section=.bootloader $WriterElf $WriterBin
    Check-Success

    # 3. Run it
    if ($Install) {
        Write-Host "$esc[94m[INSTALLING]$esc[0m Writing the module's flash via J-Link. Don't switch the module off..."
    } else {
        Write-Host "$esc[94m[CHECKING]$esc[0m Reading the module's flash via J-Link, without writing anything..."
    }
    Check-JLinkVoltage
    if (Test-Path $FlashReport) { Remove-Item $FlashReport }

    # The linker script puts report_t of flash_writer.c at 0x1006F000
    $WriterCommands = Get-LoadCommands $WriterBin @(
        "w4 0x1006F000, $([int][bool]$Install)", # The order: 1 = write
        "w4 0x1006F004, 0",             # The result
        "w4 0x1006F00C, 0"              # The address it's working on
    )
    $WriterCommands += @(
        "exitonerror 0",                # Get the report in any case
        "waithalt 300000",              # The program stops the CPU when it's done, after some seconds. This is the limit in ms
        "h",
        "exitonerror 1",
        "savebin $(Get-JLinkPath $FlashReport), 0x1006F000, 0x18",
        "q"
    )
    Write-Host "  Executing J-Link Commander..."
    Invoke-JLink $WriterCommands
    $Report = if (Test-Path $FlashReport) { [IO.File]::ReadAllBytes((Join-Path $PWD $FlashReport)) } # $LASTEXITCODE isn't 0 either if only the program didn't finish

    # 4. What it has found. The numbers are the ones in flash_writer.c
    $TryAgain = "Run it again. Until it works, the module may not start anything, but the J-Link can always connect."
    if (-not $Report) {
        Write-Host "$esc[91mERROR:$esc[0m The J-Link didn't get to the end, its last messages are above."
        if ($Install) { Write-Host $TryAgain }
        exit 1
    }
    $Result   = [BitConverter]::ToUInt32($Report, 4)
    $Problems = [BitConverter]::ToUInt32($Report, 8)
    $Address  = "0x{0:X6}" -f [BitConverter]::ToUInt32($Report, 12)

    if ($Result -gt 1) { # Below that, it stopped somewhere on the way
        $Facts = @(
            @(1, ("Flash ID: {0:X2} {1:X2} {2:X2}" -f $Report[16..18]), "", ", that's another flash"),
            @(2, ("Status registers of the flash: {0:X2} {1:X2}" -f $Report[19..20]), ", nothing is write-protected", ", it's write-protected"),
            @(4, ("eFuse byte 211: {0:X2}" -f $Report[21]), ", the J-Link can connect after a start from the flash", ", the J-Link couldn't connect anymore after a start from the flash")
        )
        foreach ($Fact in $Facts) {
            if ($Problems -band $Fact[0]) { Write-Host "  $esc[91m$($Fact[1])$($Fact[3])$esc[0m" } else { Write-Host "  $($Fact[1])$($Fact[2])" }
        }
    }

    switch ($Result) {
        2 { Write-Host "  The flash holds this build." }
        3 { Write-Host "  The flash doesn't hold this build. The first difference is at $Address." }
        4 { Write-Host "$esc[91mERROR:$esc[0m Nothing was written, because of what's in red above."; exit 1 }
        5 { Write-Host "$esc[91mERROR:$esc[0m The flash ignored the first write, so nothing has changed. It must be protected in some other way."; exit 1 }
        6 { Write-Host "$esc[91mERROR:$esc[0m The flash doesn't hold what was written. The first difference is at $Address. $TryAgain"; exit 1 }
        default {
            Write-Host "$esc[91mERROR:$esc[0m The program for the flash didn't finish (result $Result, address $Address)."
            if ($Install) { Write-Host $TryAgain }
            exit 1
        }
    }

    if (-not $Install) {
        # That program is still in the RAM. After a reset, the chip starts what's in its flash again
        Invoke-JLink ($ResetCommands + @(
            "w4 0x10000BDC, 0x00000000",    # The mark by which the chip's ROM recognises a boot loader in the RAM. With an empty flash, it would start the one that's left there
            "w4 0x40000210, 0x00200113",    # REG_SOC_FUNC_EN, bit 27 = 0: start from the flash
            "g",
            "q"
        ))
        Check-Success "Restarting"

        Write-Host "$esc[32mCheck complete.$esc[0m The module starts what's in its flash again."
        exit 0
    }

    # 5. Once more without that program: after a reset, the J-Link itself compares the flash with the files
    Write-Host "  Comparing the flash with the files..."
    Invoke-JLink ($ResetCommands + @(
        "w4 0x40000230, 0x0000D3C4",    # REG_PESOC_CLK_CTRL (rtl8195a_peri_on.h): clocks, including the flash controller's
        "w4 0x40000210, 0x00200113",    # REG_SOC_FUNC_EN: flash controller on, and bit 27 = 0: start from the flash
        "w4 0x400002C0, 0x00110001",    # REG_CPU_PERIPHERAL_CTRL: pins of the flash on
        "w4 0x40006008, 0x00000000",    # REG_SPIC_SSIENR (rtl8195a_spi_flash.h): plain reading, no interrupts, no DMA
        "w4 0x4000602C, 0x00000000",    # REG_SPIC_IMR
        "w4 0x40006010, 0x00000001",    # REG_SPIC_SER
        "w4 0x40006014, 0x00000002",    # REG_SPIC_BAUDR
        "w4 0x40006018, 0x00000000",    # REG_SPIC_TXFTLR
        "w4 0x4000601C, 0x00000000",    # REG_SPIC_RXFTLR
        "w4 0x4000604C, 0x00000000",    # REG_SPIC_DMACR
        "verifybin $(Get-JLinkPath $FlashBootLoader), 0x98000000",
        "verifybin $(Get-JLinkPath $FlashImage), 0x9800B000",
        "g",                            # The CPU still waits at its first instruction
        "q"
    ))
    Check-Success "Reading back"

    Write-Host "$esc[32mInstallation successful!$esc[0m The module starts this firmware now, and by itself whenever it gets its supply."
}
