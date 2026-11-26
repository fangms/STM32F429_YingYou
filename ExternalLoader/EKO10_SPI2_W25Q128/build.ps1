param([Parameter(Mandatory=$true)][string]$OutputRoot)
$ErrorActionPreference='Stop'
$loaderRoot=$PSScriptRoot
$repoRoot=(Resolve-Path (Join-Path $loaderRoot '../..')).Path
$output=[IO.Path]::GetFullPath($OutputRoot)
if($output.StartsWith($repoRoot,[StringComparison]::OrdinalIgnoreCase)){throw 'Output must be outside repository'}
New-Item -ItemType Directory -Path $output -Force | Out-Null
$gccBin=Join-Path $env:LOCALAPPDATA 'stm32cube/bundles/gnu-tools-for-stm32/14.3.1+st.2/bin'
$gcc=Join-Path $gccBin 'arm-none-eabi-gcc.exe'
$stem=Join-Path $output 'EKO10_SPI2_W25Q128_V0.1'
$flags=@('-std=c11','-Os','-g3','-mcpu=cortex-m4','-mthumb','-mfloat-abi=soft','-DSTM32F429xx',
  '-ffunction-sections','-fdata-sections','-ffreestanding','-fno-builtin','-fno-unwind-tables',
  '-fno-asynchronous-unwind-tables','-Wall','-Wextra','-Werror','-nostdlib',
  '-Wl,--gc-sections,--build-id=none,--no-warn-rwx-segments,--undefined=Init,--undefined=Read,--undefined=Write,--undefined=SectorErase,--undefined=StorageInfo,--undefined=LoaderStatus',
  "-I$loaderRoot","-I$repoRoot/Core/Inc","-I$repoRoot/Drivers/CMSIS/Include",
  "-I$repoRoot/Drivers/CMSIS/Device/ST/STM32F4xx/Include")
$sources=@("$loaderRoot/loader.c","$loaderRoot/hardware.c","$loaderRoot/device_info.c","$loaderRoot/runtime.c","$repoRoot/Core/Src/spi_nor.c")
& $gcc @flags @sources "-T$loaderRoot/loader.ld" "-Wl,-Map=$stem.map" '-lgcc' '-o' "$stem.elf" 2>&1 | Tee-Object -FilePath (Join-Path $output 'build.log')
if($LASTEXITCODE -ne 0){throw 'Loader build failed'}
& (Join-Path $gccBin 'arm-none-eabi-objcopy.exe') '--strip-debug' "$stem.elf" "$stem.stldr"
if($LASTEXITCODE -ne 0){throw 'STLDR export failed'}
& (Join-Path $gccBin 'arm-none-eabi-size.exe') "$stem.elf"
& (Join-Path $gccBin 'arm-none-eabi-readelf.exe') '-lSWs' "$stem.elf" | Set-Content -LiteralPath (Join-Path $output 'elf_audit.txt') -Encoding utf8
Get-FileHash -LiteralPath "$stem.elf","$stem.stldr" -Algorithm SHA256 | Select-Object Path,Hash | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'sha256.json') -Encoding utf8
Write-Output "Loader build completed: $stem.stldr"
