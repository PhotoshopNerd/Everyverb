param(
    [string]$Version = "1.0.0"
)
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path "dist-win" | Out-Null
if (Get-Command "ISCC.exe" -ErrorAction SilentlyContinue) {
    ISCC.exe "scripts\Everyverb.iss"
} else {
    Compress-Archive -Path "build\Everyverb_artefacts\Release\VST3\Everyverb.vst3" -DestinationPath "dist-win\Everyverb-$Version-Windows-VST3.zip" -Force
}
