# REL-18: compares what GitHub holds for a release with the local files it was meant to receive.
# Dot-source this file; Assert-ReleaseAssets throws with every difference it finds.
function Get-AssetProblems([string]$Name, [string]$LocalPath, $Asset) {
    if ($null -eq $Asset) { return @("${Name}: not uploaded") }
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $LocalPath).Hash.ToLowerInvariant()
    $problems = @()
    if ($Asset.state -ne "uploaded") { $problems += "${Name}: upload state is '$($Asset.state)'" }
    if ([int64]$Asset.size -ne (Get-Item -LiteralPath $LocalPath).Length) { $problems += "${Name}: size differs" }
    if ($Asset.digest -ne "sha256:$hash") { $problems += "${Name}: SHA-256 on GitHub differs from the local file" }
    return $problems
}

function Assert-ReleaseAssets {
    param(
        [Parameter(Mandatory = $true)][string[]]$Files,
        [Parameter(Mandatory = $true)]$Release   # `gh release view --json assets`, parsed
    )
    $remote = @{}
    foreach ($asset in @($Release.assets)) { $remote[$asset.name] = $asset }
    $local = @{}
    foreach ($file in $Files) { $local[(Split-Path -Leaf $file)] = $file }

    $problems = @()
    foreach ($name in $local.Keys) { $problems += Get-AssetProblems $name $local[$name] $remote[$name] }
    $problems += $remote.Keys | Where-Object { -not $local.ContainsKey($_) } | ForEach-Object { "${_}: unexpected asset" }
    if ($problems.Count -gt 0) {
        throw "Release assets do not match the local files:`n  " + ($problems -join "`n  ")
    }
}
