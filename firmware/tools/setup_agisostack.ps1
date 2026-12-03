# Изтегля AgIsoStack++ (MIT) във фиксираната, проверена версия – Windows вариант на setup_agisostack.sh
$Commit = 'fa34149dea028491d538ac93efebf9ef2bc5a108'
$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$Dest = Join-Path $Root 'components\agisostack\AgIsoStack-plus-plus'
if ((Test-Path "$Dest\.commit") -and ((Get-Content "$Dest\.commit") -eq $Commit)) {
    "AgIsoStack++ $Commit вече е изтеглен."
    return
}
if (Test-Path $Dest) { Remove-Item -Recurse -Force $Dest }
New-Item -ItemType Directory -Force -Path $Dest | Out-Null
git init -q $Dest
git -C $Dest remote add origin https://github.com/Open-Agriculture/AgIsoStack-plus-plus.git
git -C $Dest fetch -q --depth 1 origin $Commit
git -C $Dest checkout -q FETCH_HEAD
Remove-Item -Recurse -Force "$Dest\.git"
Set-Content -Path "$Dest\.commit" -Value $Commit -NoNewline
"AgIsoStack++ $Commit -> $Dest"
