# Compila a dinput8.dll (32 bits). Requer o Zig: "zig" no PATH ou "pip install ziglang".
# Uso: .\build.ps1 [-Python caminho\python.exe]
param([string]$Python = 'python')
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force build | Out-Null
$a = 'cc','-target','x86-windows-gnu','-O2','-s','-Wall','-shared','-o','build/dinput8.dll','src/dinput8.c','src/video.c','src/text.c','src/dinput8.def','-lgdi32','-luser32'
if (Get-Command zig -ErrorAction SilentlyContinue) { & zig @a } else { & $Python -m ziglang @a }
if ($LASTEXITCODE) { throw 'falha ao compilar' }
Copy-Item build/dinput8.dll dist/dinput8.dll -Force
Get-Item dist/dinput8.dll
