# A copy of a package's coopplus.ini (UTF-16, as twocopy's -PackageIni reads it) with lines added right under one of
# its existing sections: a player's setting under test without a second section of the same name (the ini reader
# stops at the first section it finds). 2026-11-22 (cs97c: [coop] death_penalty=10, the Co-op Settings path).
#   powershell -File ini_variant.ps1 -Src <package mod folder> -Dst <new folder> -Section coop -Lines 'death_penalty=10'
param([string]$Src, [string]$Dst, [string]$Section, [string[]]$Lines)
$t = [IO.File]::ReadAllText((Join-Path $Src 'coopplus.ini'), [Text.Encoding]::Unicode)
$head = "[$Section]"
$at = $t.IndexOf($head)
if ($at -lt 0) { throw "no [$Section] in $Src\coopplus.ini" }
$eol = $t.IndexOf("`n", $at)
$add = ($Lines | ForEach-Object { "$_`r`n" }) -join ''
$t = $t.Substring(0, $eol + 1) + $add + $t.Substring($eol + 1)
New-Item -ItemType Directory -Force $Dst | Out-Null
[IO.File]::WriteAllText((Join-Path $Dst 'coopplus.ini'), $t, [Text.Encoding]::Unicode)
"ini variant: $Dst\coopplus.ini ([$Section] + $($Lines -join ', '))"
