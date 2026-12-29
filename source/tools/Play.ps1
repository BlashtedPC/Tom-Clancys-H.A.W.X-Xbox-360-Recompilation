# Starts the built game.
[CmdletBinding()]
param([string]$InstallRoot, [switch]$Wait)
$ErrorActionPreference = 'Stop'
$package = Split-Path $PSScriptRoot -Parent
$install = if ($InstallRoot) { [IO.Path]::GetFullPath($InstallRoot) } else { Join-Path $package 'Installed' }
$app = Join-Path $install 'app'
if (!(Test-Path -LiteralPath (Join-Path $app 'hawx.exe'))) { throw 'Run "Start HAWX.cmd" to set the game up first.' }
$data = Join-Path $install 'data'
$arguments = @("--title.game_root=`"$install\game`"", "--title.update_root=`"$install\update`"",
    "--app.root=`"$data`"", "--app.user_root=`"$data\user`"", "--app.cache_root=`"$data\cache`"",
    "--app.log_root=`"$data\logs`"", "--app.config_file=`"$data\hawx.toml`"")
Start-Process -FilePath (Join-Path $app 'hawx.exe') -WorkingDirectory $app -ArgumentList $arguments -Wait:$Wait
