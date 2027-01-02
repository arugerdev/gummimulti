# Compiles GummiMulti for Kingdom Hearts and packs it. It needs g++ (MinGW-w64); the ZIP is left in build.
$ErrorActionPreference = "Stop"
Set-Location (Split-Path $PSScriptRoot)
Remove-Item build/kh1 -Recurse -Force -ErrorAction Ignore
New-Item -ItemType Directory -Force build/kh1 | Out-Null
& g++ -std=c++17 -O2 -Wall -shared -static -s "-Wl,--no-insert-timestamp" -o build/kh1/DINPUT8.dll kh1/native/mod.cpp -lws2_32
if ($LASTEXITCODE -ne 0) { throw "g++ failed" }
Copy-Item kh1/pack/* build/kh1/
$version = (Get-Content kh1/pack/gummihub.json -Raw | ConvertFrom-Json).version
$zip = "build/GummiMulti-KH1-$version.zip"
Compress-Archive build/kh1/* $zip -Force
"$((Get-FileHash $zip -Algorithm SHA256).Hash.ToLower())  $(Split-Path $zip -Leaf)"
