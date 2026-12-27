# Wake-on-LAN CLI (`wol`)

> Windows 전용 Wake-on-Lan 커맨드라인 도구 — 모던 C++20 / CMake

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](#)
[![Platform](https://img.shields.io/badge/platform-Windows-0078D6?logo=windows&logoColor=white)](#)
[![CMake](https://img.shields.io/badge/CMake-3.20%2B-064F8C?logo=cmake&logoColor=white)](#)
[![MSVC](https://img.shields.io/badge/compiler-MSVC%20(VS2022)-red)](#)

## 개요

동일 랜(서브넷) 또는 WAN(외부망, 포트포워딩 경유)에 있는 PC를 **매직 패킷(Magic Packet)**
UDP 전송으로 깨우는 Windows 전용 Wake-on-Lan CLI 도구입니다.

자주 부팅할 PC에 **별칭(alias)** 을 등록해 두고 MAC 주소 대신 별칭으로 부팅 명령을
보낼 수 있으며, 랜카드가 여러 개인 환경에서도 유선/무선을 가리지 않고 브로드캐스트가
전송되도록 모든 활성 어댑터에 바인딩해 발송합니다.

## 주요 기능

- 🖱️ **매직 패킷 전송** — `FF×6 + MAC×16` (102바이트) 표준 WOL 패킷을 UDP로 전송
- 🏷️ **별칭 관리** — `wol_hosts.ini`에 PC 별칭(MAC/IP/Port) 저장, 삭제, 목록 조회
- 📡 **멀티 NIC 대응** — 대상이 `255.255.255.255`이면 활성화된 **모든 로컬 IPv4
  어댑터**에 각각 바인딩하여 브로드캐스트 전송 (Wi-Fi + 이더넷 혼용 환경에서도 안전)
- 🌐 **WAN / 서브넷 브로드캐스트** — 특정 IP(공유기 WAN IP, `192.168.x.255` 등)와
  UDP 포트 지정 가능 (기본값: `255.255.255.255:9`)
- 🔤 **다양한 MAC 표기 허용** — `AA:BB:CC:DD:EE:FF`, `AA-BB-CC-DD-EE-FF`, 공백 구분 모두 인식
- 📦 **정적 런타임(/MT)** — Visual C++ 재배포 패키지 불필요, exe 하나로 실행
- 🧰 **설치 자동화** — VS Code 빌드 태스크 / NSIS 인스톨러로 설치 + 사용자 PATH 자동 등록

## 요구 사항

| 항목 | 버전 |
|---|---|
| OS | Windows 10 / 11 (Winsock2, IP Helper API 사용) |
| 컴파일러 | MSVC — Visual Studio 2022 (C++20 `std::format` 필요) |
| 빌드 도구 | CMake 3.20 이상 |
| 선택 | NSIS (인스톨러 `.exe` 패키징 시에만 필요, `choco install nsis`) |

## 빌드

### 1) VS Code (권장 — 빌드 + 설치 + PATH 등록 원샷)

`.vscode/tasks.json`에 정의된 기본 빌드 태스크를 실행합니다.

1. VS Code에서 프로젝트 열기 (CMake Tools 확장 권장)
2. `Ctrl+Shift+B` 실행
3. `.vscode/install.ps1`이 다음을 자동으로 수행:
   - CMake 구성 → Release 빌드 → 설치
   - 설치 위치: `%LOCALAPPDATA%\Programs\WakeOnLan\bin\wol.exe`
   - `wol_hosts.ini` 기본 템플릿 생성 (기존 설정이 있으면 보존)
   - 사용자 PATH 환경 변수에 bin 폴더 자동 추가

새 터미널에서 바로 `wol` 명령을 사용할 수 있습니다.

### 2) 수동 CMake 빌드

```powershell
cmake -B build
cmake --build build --config Release
```

결과물: `build\bin\Release\wol.exe`

### 3) NSIS 인스톨러 만들기 (선택)

```powershell
cmake -B build
cmake --build build --config Release
cmake --install build --config Release --prefix "$env:LOCALAPPDATA\Programs\WakeOnLan"
cd build
cpack -G NSIS -C Release
```

`build` 폴더에 `WakeOnLan-1.0.0-win64.exe` 인스톨러가 생성되며, 설치 시 PATH 자동
등록 옵션(`CPACK_NSIS_MODIFY_PATH ON`)이 켜져 있습니다.

## 사용법

```
Usage:
  wol <MAC_ADDRESS | ALIAS> [-i <IP>] [-p <PORT>]
  wol -a <ALIAS> <MAC_ADDRESS> [-i <IP>] [-p <PORT>]
  wol -d <ALIAS>
  wol -l

Options:
  -i <IP>       Target WAN IP or Broadcast IP (default: 255.255.255.255)
  -p <PORT>     Target UDP port (1-65535, default: 9)
  -a <ALIAS>    Save/Update a PC alias with MAC, IP, and Port
  -d <ALIAS>    Delete a saved PC alias
  -l            List all saved PC aliases
```

### 예시

```powershell
# 직접 MAC 주소로 Wake-on-Lan (기본: 255.255.255.255:9 로 브로드캐스트)
wol 11:22:33:44:55:66

# 특정 IP(서브넷 브로드캐스트 또는 WAN IP)와 포트 지정
wol 11:22:33:44:55:66 -i 203.0.113.45 -p 9

# 별칭 등록 (MAC + WAN IP + 포트 저장) 후 별칭으로 부팅
wol -a home 11:22:33:44:55:66 -i 203.0.113.45
wol home

# 저장된 별칭 목록 조회 / 별칭 삭제
wol -l
wol -d home
```

성공 시 `Magic packet sent successfully!` 메시지와 함께 종료 코드로 `0`을 반환합니다.

## 별칭 설정 파일 (`wol_hosts.ini`)

별칭은 **실행 파일(wol.exe)이 위치한 폴더**의 `wol_hosts.ini`에 저장됩니다.
`-a`로 별칭을 등록하면 파일이 자동으로 생성/갱신되며, INI 형식이므로 직접 편집도 가능합니다.

```ini
; 주석은 ; 또는 # 으로 작성합니다
;Wake-on-LAN Saved Hosts Configuration

[home]                          ; 별칭 이름 (섹션 이름)
mac=11:22:33:44:55:66           ; MAC 주소 (: 또는 - 구분자 모두 허용)
ip=203.0.113.45                 ; 대상 IP (기본: 255.255.255.255)
port=9                          ; UDP 포트 (기본: 9)

[office]
mac=AA-BB-CC-DD-EE-FF
ip=255.255.255.255
port=9
```

## 전송 방식

| 대상 IP | 동작 |
|---|---|
| `255.255.255.255` (기본) | `GetAdaptersAddresses`로 활성 IPv4 어댑터(루프백/다운 제외)를 모두 조회 후, 각 어댑터에 바인딩해서 브로드캐스트 전송 |
| 특정 IP (서브넷 브로드캐스트 / WAN IP) | 기본 라우팅 테이블을 따라 전송 — 공유기 포트포워딩을 통한 WAN Wake에 사용 |

매직 패킷 구성은 표준을 따릅니다: `FF FF FF FF FF FF` + `MAC 주소 × 16회` = 총 102바이트 UDP.

## WOL이 작동하지 않을 때 확인 사항

- **대상 PC**: BIOS/UEFI에서 `Wake on LAN` / `Power On by PCI-E` 활성화
- **대상 NIC**: 장치 관리자 → NIC 속성 → 전원 관리에서 "매직 패킷으로 절전 해제" 허용,
  고급 탭에서 "Shutdown Wake-On-Lan" / "Energy Efficient Ethernet" 등 전원 절전 옵션 확인
- **Windows 빠른 시작**: 켜진 상태에서의 절전 thì 문제없지만, 종료(shutdown) 후 부팅이
  안 된다면 제어판 → 전원 옵션 → "빠른 시작 해제" 시도
- **WAN Wake인 경우**: 공유기에서 UDP 9번(또는 지정한 포트) 포트포워딩 + 대상 PC의
  ARP/MAC 바인딩 유지 설정 필요
- **방화벽**: 발신 측 방화벽이 UDP 트래픽을 막지 않는지 확인

## 프로젝트 구조

```
.
├── main.cpp            # 전체 로직 (인자 파싱, INI 설정, 매직 패킷 생성/전송)
├── CMakeLists.txt      # C++20 / MSVC(/utf-8, /MT) / CPack(NSIS) 빌드 설정
├── README.md
├── .vscode/
│   ├── install.ps1     # 빌드+설치+PATH 자동 등록 스크립트
│   ├── tasks.json      # 기본 빌드 태스크 (Ctrl+Shift+B)
│   ├── launch.json     # 디버그 구성 (F5)
│   └── settings.json   # CMake Tools / IntelliSense 설정
└── build/              # 빌드 출력 (저장소에 커밋하지 않음)
```

## 라이선스

이 프로젝트는 [MIT License](LICENSE) 하에서 배포됩니다.
누구나 자유롭게 사용할 수 있으며, 저작권 고지만 유지된다면
수정·배포·상업적 이용이 모두 가능합니다. 자세한 내용은 [LICENSE](LICENSE) 파일을 참고하세요.