param([string]$Saida = (Join-Path $env:TEMP 'onda-totem'), [string[]]$Mais = @())
# Compila o filtro com o MSVC, sem runtime a instalar. A biblioteca de importacao sai da lista de funcoes da obs.dll.
# Entra: esta pasta. Sai, em <Saida>\obj: onda-totem.dll (casca e miolo juntos) e onda-totem-instalar.exe (com a DLL dentro).
# A DLL que sai daqui ainda nao tem assinatura: quem assina e quem publica, com a chave que fica fora do repositorio.
$ErrorActionPreference = 'Stop'
$O = $PSScriptRoot; $D = $Saida
$M = (Get-ChildItem "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022\*\VC\Tools\MSVC\*", "$env:ProgramFiles\Microsoft Visual Studio\2022\*\VC\Tools\MSVC\*" -ErrorAction SilentlyContinue | Sort-Object Name | Select-Object -Last 1).FullName
$K = "${env:ProgramFiles(x86)}\Windows Kits\10"; $V = (Get-ChildItem "$K\Include" -Directory | Where-Object Name -like '10.*' | Sort-Object Name | Select-Object -Last 1).Name
$env:INCLUDE = "$M\include;$K\Include\$V\ucrt;$K\Include\$V\um;$K\Include\$V\shared"; $env:LIB = "$M\lib\x64;$K\Lib\$V\ucrt\x64;$K\Lib\$V\um\x64"; $env:PATH = "$M\bin\Hostx64\x64;$env:PATH"
New-Item -ItemType Directory -Force "$D\obj" | Out-Null
$f = Select-String -Path "$O\obs_min.h" -Pattern '^OBS_DLL .*?(\w+)\(' | ForEach-Object { $_.Matches[0].Groups[1].Value }
"LIBRARY obs.dll`r`nEXPORTS`r`n" + ($f -join "`r`n") | Out-File "$D\obj\obs.def" -Encoding ascii
lib /nologo /machine:x64 /def:"$D\obj\obs.def" /out:"$D\obj\obs.lib" | Out-Null
cl /nologo /std:c++20 /O2 /MT /EHsc /W3 /utf-8 /LD @Mais "$O\casca.cpp" "$O\plugin.cpp" "$O\visao.cpp" "$O\onda.cpp" "$O\diario.cpp" "$O\avisos.cpp" "$O\lista.cpp" "$O\recarga.cpp" "$O\troca.cpp" "$O\maquina.cpp" /Fo"$D\obj\" /Fe"$D\obj\onda-totem.dll" /link "$D\obj\obs.lib" gdi32.lib winhttp.lib bcrypt.lib ole32.lib windowscodecs.lib dxgi.lib pdh.lib powrprof.lib iphlpapi.lib advapi32.lib user32.lib
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$env:PATH = "$K\bin\$V\x64;$env:PATH"                # o instalador leva a DLL dentro dele
# /dependentloadflag:0x800: as DLLs de que o instalador depende so sao procuradas na pasta do Windows, nunca ao lado dele
rc /nologo /i "$D\obj" /i "$O\instalar" /fo "$D\obj\instalar.res" "$O\instalar\instalar.rc"
cl /nologo /std:c++20 /O2 /MT /EHsc /W3 /utf-8 "$O\instalar\instalar.cpp" /Fo"$D\obj\instalar.obj" /Fe"$D\obj\onda-totem-instalar.exe" /link "$D\obj\instalar.res" /manifest:no /dependentloadflag:0x800 user32.lib shell32.lib advapi32.lib /subsystem:windows
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Get-Item "$D\obj\onda-totem.dll", "$D\obj\onda-totem-instalar.exe" | Select-Object FullName, Length
