# Compile MeshLink.exe avec le compilateur C# fourni par Windows (.NET Framework 4.x) : .\build.ps1
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot; $out = Join-Path $root 'dist'
New-Item -ItemType Directory -Force $out | Out-Null
$fw = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319'
# Empreintes des firmwares, integrees au programme pour verifier ce qu'il ecrit dans l'ecran
$list = Join-Path $out 'firmware.txt'
if (Test-Path "$out\firmware\*.bin") {
  Get-ChildItem "$out\firmware\*" -Include *.bin,*.uf2 | ForEach-Object { "$($_.Name) $((Get-FileHash $_ -Algorithm SHA256).Hash.ToLower())" } | Set-Content $list -Encoding ascii
} elseif (-not (Test-Path $list)) { '' | Set-Content $list -Encoding ascii }
$a = @('/nologo','/target:winexe','/platform:anycpu','/optimize+','/codepage:65001','/warn:4',"/out:$out\MeshLink.exe","/win32icon:$root\MeshLink.ico","/win32manifest:$root\src\app.manifest",
  '/r:System.dll','/r:System.Core.dll','/r:System.Drawing.dll','/r:System.Windows.Forms.dll','/r:System.Web.Extensions.dll',"/r:$fw\System.IO.Compression.dll","/r:$fw\System.IO.Compression.FileSystem.dll",
  "/resource:$root\src\ecran.png,ecran.png","/resource:$list,firmware.txt","/resource:$root\src\apk.png,apk.png")
# Interface PC (python app/build-windows.py), integree : une seule chose a lancer
if (Test-Path "$out\MeshLinkPC.exe") { $a += "/resource:$out\MeshLinkPC.exe,MeshLinkPC.exe" } else { Write-Warning "MeshLinkPC.exe absent : MeshLink.exe sera sans l'interface" }
& "$fw\csc.exe" @a (Get-ChildItem "$root\src\*.cs").FullName
if ($LASTEXITCODE -ne 0) { throw 'Echec de la compilation' }
"OK : dist\MeshLink.exe"
