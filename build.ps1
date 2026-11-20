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
$BuildDir = "build\$ConfigName"
$ObjDir   = "$BuildDir\obj"
$BinDir   = "bin\$ConfigName"

$FirmwareElf = "$BinDir\my_firmware.elf"
$FirmwareBin = "$BinDir\my_firmware.bin"
$FirmwareMap = "$BinDir\my_firmware.map"

# --- Helper Function ---
function Check-Success {
    if ($LASTEXITCODE -ne 0) {
        Write-Host "$esc[91mBuild failed!$esc[0m"
        exit 1
    }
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
if (-not (Test-Path $ObjDir)) { New-Item -ItemType Directory -Path $ObjDir | Out-Null }
if (-not (Test-Path $BinDir)) { New-Item -ItemType Directory -Path $BinDir | Out-Null }

# ==========================================
# 2. LINKER SCRIPT DISCOVERY
# ==========================================
Write-Host "$esc[94m[CONFIG]$esc[0m Setup..."
$linkerFiles = Get-ChildItem -Path "ld" -Filter "*.ld"
if ($linkerFiles.Count -eq 0) { Write-Host "$esc[91mERROR:$esc[0m No .ld file found!"; exit 1 }
if ($linkerFiles.Count -gt 1) { Write-Host "$esc[91mERROR:$esc[0m Multiple .ld files found!"; exit 1 }
$LinkerScript = $linkerFiles.FullName

# ==========================================
# 3. COMPILING
# ==========================================
Write-Host "$esc[94m[COMPILING]$esc[0m Configuration: $ConfigName"
$SourceFiles = Get-ChildItem -Path src -Include *.c, *.s, *.S -Recurse
$ObjectFiles = @()

foreach ($file in $SourceFiles) {
    $OutputFile = "$ObjDir\$($file.BaseName).o"
    $ObjectFiles += $OutputFile

    # --- Incremental Build Logic ---
    # Since we preserve the folder, only compile if source is newer than object
    if (Test-Path $OutputFile) {
        $SrcTime = (Get-Item $file.FullName).LastWriteTime
        $ObjTime = (Get-Item $OutputFile).LastWriteTime
        if ($SrcTime -le $ObjTime -and -not $Rebuild) {
            Write-Host "  $esc[90mSkipping $($file.Name) (up to date)$esc[0m"
            continue
        }
    }

    Write-Host "  Compiling $($file.Name)..."

    $CompileArgs = @(
        "-mcpu=cortex-m4",
        "-mthumb",
        "-mfloat-abi=hard",
        "-mfpu=fpv4-sp-d16",
        "-I./include",
        "-I./secrets",
        "-I./registers/dfp",
        "-I./registers/cmsis",
        "-ffunction-sections",
        "-fdata-sections",
        "--specs=nosys.specs",
        "-fdiagnostics-color=always",
        "-Wunused"
    )

    # Configuration specific flags
    if ($Debug) {
        $CompileArgs += @("-O0", "-g3", "-DDEBUG")
    } else {
        $CompileArgs += @("-O2", "-DNDEBUG") # Release optimizations
    }

    # Headers Only vs Full Compile
    if ($HeadersOnly) {
        $CompileArgs += "-fsyntax-only"
    } else {
        $CompileArgs += "-c"
    }

    # Language enforcements
    if ($file.Extension -eq ".c") {
        $CompileArgs += @("-std=c23", "-x", "c")
    }

    $CompileArgs += @("-o", $OutputFile, $file.FullName)

    arm-none-eabi-gcc @CompileArgs
    Check-Success
}

# If Headers Only was requested, we stop here.
if ($HeadersOnly) {
    Write-Host "$esc[32mSyntax check (Headers Only) complete.$esc[0m"
    exit 0
}

# ==========================================
# 4. LINKING
# ==========================================
Write-Host "$esc[94m[LINKING]$esc[0m"
$LinkArgs = @(
    "-mcpu=cortex-m4",
    "-mthumb",
    "-mfloat-abi=hard",
    "-mfpu=fpv4-sp-d16",
    "--specs=nosys.specs",
    "-Wl,-Map=$FirmwareMap,--cref",
    "-Wl,--gc-sections",
    "-nostartfiles",
    "-T", $LinkerScript,
    $ObjectFiles,
    "-o", $FirmwareElf
)

arm-none-eabi-gcc @LinkArgs
Check-Success

# ==========================================
# 5. CREATING BINARY
# ==========================================
Write-Host "$esc[94m[CREATING BINARY]$esc[0m"
$ObjcopyArgs = @("-O", "binary", $FirmwareElf, $FirmwareBin)
arm-none-eabi-objcopy @ObjcopyArgs
Check-Success

Write-Host "$esc[32mBuild successful! Output: $BinDir$esc[0m"

# ==========================================
# 6. PROGRAMMING (Flashing)
# ==========================================
if ($Program) {
    Write-Host "$esc[94m[PROGRAMMING]$esc[0m Flashing to board via J-Link..."

    # 1. Define J-Link connection parameters
    $Device = "ATSAME53J20A"
    $Interface = "SWD"
    $Speed = "1000"
    
    # J-Link `loadfile` commands prefer absolute paths with forward slashes
    $ElfAbsPath = (Get-Item $FirmwareElf).FullName -replace '\\', '/'
    $JLinkScript = "$BinDir\flash.jlink"

    # 2. Dynamically generate the J-Link Commander script
    # Note: 'h' halts the CPU (good practice before flashing), 'q' quits so the script doesn't hang
    @"
h
loadfile $ElfAbsPath
r
g
q
"@ | Out-File -FilePath $JLinkScript -Encoding ASCII

    # 3. Define the arguments for JLink.exe
    $JLinkArgs = @(
        "-device", $Device,
        "-if", $Interface,
        "-speed", $Speed,
        "-autoconnect", "1",
        "-NoGui", "1",
        "-CommanderScript", $JLinkScript
    )

    # 4. Execute J-Link (Assumes JLink.exe is in your system PATH)
    Write-Host "  Executing J-Link Commander..."
    
    # We use '&' to tell PowerShell to invoke the command, 
    # and we pipe the output to strip out the backspace (\x08) characters
    & JLink.exe @JLinkArgs 2>&1 | ForEach-Object { $_.ToString() -replace "[\x08]", "" }
    
    # JLink.exe correctly sets $LASTEXITCODE to 0 on success, so our helper function works perfectly
    Check-Success

    Write-Host "$esc[32mProgramming successful!$esc"
}
