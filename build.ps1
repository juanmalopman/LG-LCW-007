# --- Function to check for command success ---
function Check-Success {
    if ($LASTEXITCODE -ne 0) {
        Write-Host "$esc[91mBuild failed!$esc[0m"
        exit 1
    }
}

# --- Dynamic Linker Script Discovery ---
# Define the escape character. [char]27 is the ASCII code for ESCAPE.
$esc = [char]27
Write-Host "$esc[94m[CONFIG]$esc[0m"
Write-Host "  Finding linker script..."

# 1. Search for all files ending in .ld inside the 'ld' directory
$linkerFiles = Get-ChildItem -Path "ld" -Filter "*.ld"

# 2. Check if the search returned zero files
if ($linkerFiles.Count -eq 0) {
    Write-Host "$esc[91mERROR:$esc[0m No linker script (.ld file) found in the /ld directory!"
    exit 1 # Stop the script
}

# 3. Check if the search returned more than one file
if ($linkerFiles.Count -gt 1) {
    Write-Host "$esc[91mERROR:$esc[0m Found multiple linker scripts in the /ld directory. Please ensure only one exists."
    $linkerFiles.FullName | ForEach-Object { Write-Host "  - $_" } # List the files it found
    exit 1 # Stop the script
}

# 4. If we get here, we know there is exactly one file. Get its full path.
$LinkerScript = $linkerFiles.FullName
Write-Host "  Using linker script: $LinkerScript"

# --- Clean and Prepare ---
Write-Host "$esc[94m[CLEANING]$esc[0m"
if (Test-Path bin) { Remove-Item -Recurse -Force bin }
if (Test-Path obj) { Remove-Item -Recurse -Force obj }
New-Item -ItemType Directory -Name bin | Out-Null
New-Item -ItemType Directory -Name obj | Out-Null

# --- Compile ---
Write-Host "$esc[94m[COMPILING]$esc[0m"
# Excludes *.cpp and *.cc files natively by only filtering C and Assembly files
$SourceFiles = Get-ChildItem -Path src -Include *.c, *.s, *.S -Recurse
$ObjectFiles = @()

foreach ($file in $SourceFiles)
{
    Write-Host "  Compiling $($file.Name)..."
    $OutputFile = "obj/$($file.BaseName).o"
    $ObjectFiles += $OutputFile

    # 1. Define base compile arguments in an array
    $CompileArgs = @(
        "-mcpu=cortex-m4",
        "-mthumb",
        "-mfloat-abi=hard",
        "-mfpu=fpv4-sp-d16",
        "-c",
        "-I./include",
        "-I./dfp",
        "-O2",
        "-g",
        "-ffunction-sections",
        "-fdata-sections",
        "--specs=nosys.specs",
        "-fdiagnostics-color=always"
    )

    # 2. Apply C23 Standard and enforce C-only (no C++)
    # We apply this ONLY to .c files. Applying C-standards to Assembly (.s/.S) causes compiler errors.
    if ($file.Extension -eq ".c") {
        $CompileArgs += @(
            "-std=c23",   # Compile using the C23 Standard
            "-x", "c"     # Explicitly tell GCC to treat the file as C only, forbidding C++
        )
    }

    # 3. Add Output and Input files to the end of the argument list
    $CompileArgs += @("-o", $OutputFile, $file.FullName)

    # 4. "Splat" the arguments to the command
    arm-none-eabi-gcc @CompileArgs
    Check-Success
}

# --- Link ---
Write-Host "$esc[94m[LINKING]$esc[0m"

# 1. Define all linker arguments in an array.
$LinkArgs = @(
    "-mcpu=cortex-m4",
    "-mthumb",
    "-mfloat-abi=hard",
    "-mfpu=fpv4-sp-d16",
    "--specs=nosys.specs",
    "-Wl,-Map=bin/my_firmware.map,--cref",
    "-Wl,--gc-sections",
    "-nostartfiles",
    "-T", $LinkerScript,
    $ObjectFiles,
    "-o", "bin/my_firmware.elf"
)

# 2. "Splat" the arguments to the linker command
# Because we are using 'gcc' rather than 'g++', the C++ standard library will NOT be linked
arm-none-eabi-gcc @LinkArgs
Check-Success

# --- Create Binary ---
Write-Host "$esc[94m[CREATING BINARY]$esc[0m"

$ObjcopyArgs = @(
    "-O", "binary",
    "bin/my_firmware.elf",
    "bin/my_firmware.bin"
)
arm-none-eabi-objcopy @ObjcopyArgs
Check-Success

# --- Cleanup ---
Write-Host "$esc[94m[CLEANING UP]$esc[0m"
if (Test-Path -Path obj) {
    Remove-Item -Recurse -Force obj
}

Write-Host ""
Write-Host "$esc[32mBuild successful!$esc"