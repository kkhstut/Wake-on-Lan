$ErrorActionPreference = "Stop"

$installDir = "$env:LOCALAPPDATA\Programs\WakeOnLan"
$binDir = "$installDir\bin"
$iniPath = "$binDir\wol_hosts.ini"

# 1. CMake 구성, Release 빌드 및 설치
cmake -B build
cmake --build build --config Release
cmake --install build --config Release --prefix $installDir

# 2. wol_hosts.ini 파일이 없으면 기본 템플릿 생성 (기존 설정 보호)
if (-not (Test-Path $iniPath)) {
    @'
; Wake-on-LAN Saved Hosts Configuration

[home]
mac=AA:BB:CC:DD:EE:FF
ip=203.0.113.45
port=9

[office]
mac=11-22-33-44-55-66
ip=255.255.255.255
port=9
'@ | Set-Content -Path $iniPath -Encoding UTF8
    Write-Host "[Success] Created default config: $iniPath" -ForegroundColor Green
} else {
    Write-Host "[Info] Existing config preserved: $iniPath" -ForegroundColor Cyan
}

# 3. 사용자 PATH 환경 변수 자동 추가
$userPath = [Environment]::GetEnvironmentVariable("Path", "User")
if ($userPath -notlike "*$binDir*") {
    $newPath = if ([string]::IsNullOrWhiteSpace($userPath)) { $binDir } else { "$userPath;$binDir" }
    [Environment]::SetEnvironmentVariable("Path", $newPath, "User")
    Write-Host "[Success] Added to User PATH: $binDir" -ForegroundColor Green
} else {
    Write-Host "[Info] Already in User PATH: $binDir" -ForegroundColor Cyan
}

Write-Host "[Complete] Installed to: $binDir\wol.exe" -ForegroundColor Green