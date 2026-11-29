# OBS launches these helpers beside PlayTape.exe to detect GPU encoder support.
$EncoderRuntimeFiles = @(
    "bin\64bit\obs-amf-test.exe", "core\obs-ffmpeg\obs-ffmpeg.dll",
    "bin\64bit\obs-nvenc-test.exe", "core\obs-nvenc\obs-nvenc.dll",
    "bin\64bit\obs-qsv-test.exe", "core\obs-qsv11\obs-qsv11.dll"
)
$EncoderProbeNames = @($EncoderRuntimeFiles | Where-Object { $_ -like "*-test.exe" } | Split-Path -Leaf)

function Assert-EncoderRuntime([string]$Root) {
    foreach ($file in $EncoderRuntimeFiles) {
        if (-not (Test-Path -LiteralPath (Join-Path $Root $file) -PathType Leaf)) {
            throw "Package is missing a required encoder runtime file: $file"
        }
    }
}
