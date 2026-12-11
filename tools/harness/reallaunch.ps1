# Starts the game the way Steam does (a hand-started exe relaunches itself through Steam unless these two are set),
# with NO test role: the mod reads cdmp.ini / coopplus.ini as on a player's PC. Used by realtitle.sh only.
$bin = 'D:\SteamLibrary\steamapps\common\Crimson Desert\bin64'
$env:SteamAppId = '3321460'; $env:SteamGameId = '3321460'
Remove-Item Env:CDMP_ROLE, Env:CDMP_SANDBOX_ADD, Env:CDMP_SANDBOX_ONLY -ErrorAction SilentlyContinue
$p = Start-Process "$bin\CrimsonDesert.exe" -ArgumentList 'PlatformServiceType=Steam' -WorkingDirectory $bin -PassThru
"pid=$($p.Id)"
