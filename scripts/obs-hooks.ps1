# C-06: official signed OBS win-capture hook binaries used by PlayTape packages.
# The source archive is the official OBS Studio 33.0.1 Windows x64 release.
# Keep this file in sync with the OBS version in docs/playtape/UPSTREAM_STRATEGY.md.
$ObsHooks = @{
    Version   = "33.0.1"
    ZipUrl    = "https://github.com/obsproject/obs-studio/releases/download/33.0.1/OBS-Studio-33.0.1-Windows-x64.zip"
    ZipSha256 = "0D9436451C2D772B33428E3FDAE9776F071895C335DE17283176306FB72651D3"
    Files     = @(
        @{ Name = "graphics-hook32.dll"; Entry = "core/win-capture/data/graphics-hook32.dll"; Sha256 = "91DA13C278AC67518892761584AE50C1A285AD0FF18189150915220DADBB0BEC" },
        @{ Name = "graphics-hook64.dll"; Entry = "core/win-capture/data/graphics-hook64.dll"; Sha256 = "C37F441229C321DAFC98DC7F2176ACC778AAE3B967941FD21A3B6A23865021C2" },
        @{ Name = "get-graphics-offsets32.exe"; Entry = "core/win-capture/data/get-graphics-offsets32.exe"; Sha256 = "DA5199E2D12AE1D43356718D2CDF24D58D97099496287ADFC387151E34B676FA" },
        @{ Name = "get-graphics-offsets64.exe"; Entry = "core/win-capture/data/get-graphics-offsets64.exe"; Sha256 = "B001F5DE4A524016825DB0172B2B0A17295B65334B44317620A8C0F3739D7B13" },
        @{ Name = "inject-helper32.exe"; Entry = "core/win-capture/data/inject-helper32.exe"; Sha256 = "087532319064BFAC13274077C26779BFEB2003DF050526D007F00CCEA3A166C6" },
        @{ Name = "inject-helper64.exe"; Entry = "core/win-capture/data/inject-helper64.exe"; Sha256 = "C7A3179FC5CF627A1D7CB1188DC88C47F642A96BC4A2D7997E770231BE0F6BAD" }
    )
}

function Assert-ObsHookFile {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$ExpectedSha256
    )

    if (-not (Test-Path -LiteralPath $Path)) {
        throw "OBS hook binary is missing: $Path"
    }

    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if ($actual -ne $ExpectedSha256) {
        throw "OBS hook SHA-256 mismatch for $Path (expected $ExpectedSha256, got $actual)"
    }

    $signature = Get-AuthenticodeSignature -LiteralPath $Path
    if ($signature.Status -ne "Valid") {
        throw "OBS hook signature is not valid for $Path (status: $($signature.Status))"
    }
    if (-not $signature.SignerCertificate -or $signature.SignerCertificate.Subject -notmatch "OBS Project") {
        throw "OBS hook is not signed by the OBS Project: $Path"
    }
}

