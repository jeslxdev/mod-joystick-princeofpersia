# Compila e roda os testes contra dist\dinput8.dll. Nao abre o jogo.
# Uso: .\tests\run.ps1 [-Python python.exe] [-GameDir pasta-do-jogo] [-Perfil Profiles\NOME\Profile.DAT]
# O teste "popvideo" usa as rotinas de texto e camera do POP.EXE instalado e um Direct3D em janela oculta.
# O teste "popinput" usa as rotinas de input do POP.EXE instalado e um perfil criado com o mod;
# sem -Perfil ele e pulado.
param([string]$Python = 'python',
      [string]$GameDir = 'C:\Program Files (x86)\Steam\steamapps\common\Prince of Persia The Sands of Time',
      [string]$Perfil)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
$zig = [bool](Get-Command zig -ErrorAction SilentlyContinue)
function Invoke-Cc { $a = @('cc','-target','x86-windows-gnu','-O1','-w') + $args
    if ($zig) { & zig @a } else { & $Python -m ziglang @a }
    if ($LASTEXITCODE) { throw 'falha ao compilar os testes' } }
New-Item -ItemType Directory -Force build | Out-Null
Invoke-Cc -shared -o build/fakexi.dll tests/fakexi.c tests/fakexi.def
Invoke-Cc -o build/harness.exe tests/harness.c -ldxguid -ldinput8 -luser32
$runs = @(@('harness','harness',''), @('uptime','harness','uptime'))
$env:POPDIR = $GameDir
if (Test-Path "$GameDir\POP.EXE") {
    Invoke-Cc -fno-sanitize=all '-Wl,--image-base=0x10000000' -o build/popvideo.exe tests/popvideo.c -ld3d9 -luser32
    $runs += @(@('popvideo','popvideo',''), @('ritmo','popvideo',''), @('recusa','popvideo',''))
}
if ($Perfil) {
    Invoke-Cc -fno-sanitize=all '-Wl,--image-base=0x10000000' -o build/popinput.exe tests/popinput.c -ldxguid -ldinput8 -luser32 -lwinmm
    $env:POPPROFILE = $Perfil; $runs += ,@('popinput','popinput','')
}
$ini = (Get-Content dist/PopXboxPad.ini) -replace '^XInputDll=.*','XInputDll=fakexi.dll' -replace '^Log=.*','Log=1'
$runs = @($runs | Where-Object { $_[0] -ne 'ritmo' }) + @($runs | Where-Object { $_[0] -eq 'ritmo' } | ForEach-Object { ,$_ })
$procs = @()
foreach ($r in $runs) {
    # o ritmo se mede sozinho: os outros testes disputam o processador
    if ($r[0] -eq 'ritmo') { foreach ($q in $procs) { $null = $q.WaitForExit(60000) } }
    $d = "build/run-$($r[0])"; New-Item -ItemType Directory -Force $d | Out-Null
    Copy-Item dist/dinput8.dll, build/fakexi.dll, "build/$($r[1]).exe" $d -Force
    $t = $ini
    if ($r[1] -eq 'popvideo') { $t = $ini -replace '^Icones=.*','Icones=2' }
    if ($r[0] -eq 'popvideo') { $t = $t -replace '^CapturarCada=.*','CapturarCada=1' }
    $t | Set-Content "$d/PopXboxPad.ini" -Encoding ascii
    $env:RITMO = if ($r[0] -eq 'ritmo') { '1' } else { $null }
    $env:LEGENDAS = if ($r[0] -eq 'popvideo') { '1' } else { $null }
    Remove-Item "$d/*.bmp", "$d/*.log" -ErrorAction SilentlyContinue
    $env:RECUSAR = if ($r[0] -eq 'recusa') { '1' } else { $null }
    $dir = (Resolve-Path $d).Path
    $p = @{ FilePath = "$dir\$($r[1]).exe"; WorkingDirectory = $dir; PassThru = $true; WindowStyle = 'Hidden'; RedirectStandardOutput = "$dir\saida.txt" }
    if ($r[2]) { $p.ArgumentList = $r[2] }
    $x = Start-Process @p; $null = $x.Handle; $procs += $x
}
$bad = 0; $i = 0
foreach ($p in $procs) {
    if (-not $p.WaitForExit(60000)) { $p.Kill() }
    $f = "build/run-$($runs[$i][0])/saida.txt"; $ok = @(Select-String '^ok ' $f).Count
    if ($p.ExitCode -ne 0) { $bad++; Select-String '^FAIL' $f | ForEach-Object Line }
    "{0,-9} {1} verificacoes ok, codigo {2}" -f $runs[$i][0], $ok, $p.ExitCode; $i++
}
exit $bad
