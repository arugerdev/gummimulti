# Compiles GummiMulti and packs it as GummiHub wants it. The ZIP is left in build.
#   .\build.ps1            needs g++ (MinGW-w64) and gummiforge, which comes with the code of GummiHub
#   .\build.ps1 -Forge C:\where\it\is\gummiforge.exe
param([string]$Forge = "gummiforge")
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
function Need($what) { if ($LASTEXITCODE -ne 0) { throw "$what failed" } }

& g++ -O2 -Wall -shared -static -s "-Wl,--no-insert-timestamp" -o mod/code/Scripts/net.dll native/net.cpp -lshell32 -lole32
Need "g++"
& $Forge check mod
Need "gummiforge check"
New-Item -ItemType Directory -Force build | Out-Null
$version = (Get-Content mod/gummihub.json -Raw | ConvertFrom-Json).version
$zip = "build/GummiMulti-$version.zip"
& $Forge build mod -o $zip --force
Need "gummiforge build"
"$((Get-FileHash $zip -Algorithm SHA256).Hash.ToLower())  $(Split-Path $zip -Leaf)"
