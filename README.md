# KWCE — Korean Wii Complete Edition (베타)

국내판 Wii(RVL-001, 시스템 메뉴 4.3K)용 비공식 패치.

- 막혀 있던 **게임큐브 디스크 실행·메모리카드 관리** 복원, 디스크 채널에서 **DVD 재생**(선택)
- 한국에 출시되지 않은 채널 한글화: 날씨, 뉴스, 모두의 투표, Mii 콘테스트, Wii의 방, 닌텐도 채널, 인터넷, 커비 TV, 디지털 카메라 프린트, 음식 배달, TV 가이드, 주소 설정, Wii 스피크 (온라인 기능은 [WiiLink](https://wiilink.ca) 서비스 이용)

## 1.0.13 베타

DVD HOME 메뉴의 버튼 탐색과 그리기를 최적화했습니다. Windows 패처와 Wii 설치 도구에는 한국어 그래픽 화면을 적용했습니다. 기존 DVD 사용자는 새 파일을 복사한 뒤 디스크 모드를 다시 적용하고 Priiloader에서 저장하세요. [전체 변경 내역](docs/release/PATCHLOG-1.0.13-beta-ko.md)

## 다운로드

[Releases](../../releases)에서 `KWCE-Patcher-…-win.zip`을 받으세요. 닌텐도 파일은 들어 있지 않고, 패처가 PC에서 닌텐도 업데이트 서버·WiiLink 서버의 원본을 받아 패치합니다.

## 사용법

준비물: 홈브류 채널, d2x cIOS 249, Priiloader(최신 0.10.0 권장, 0.7 등 옛 판은 핵 파일을 못 읽음)가 설치된 국내판 Wii ([wii.hacks.guide](https://wii.hacks.guide/)), FAT32 SD 카드, Windows 10/11(64비트). 시작 전에 BootMii로 NAND 백업을 권장합니다.

1. Windows에서 ZIP을 풀고 `KWCE-Patcher.exe`를 실행해 구성을 고릅니다. 기본 한국어 채널은 SD 약 659.1MB, 지역별 대체판 포함은 약 864.3MB, 게임큐브·DVD만 준비하면 약 32.1MB입니다.
2. Wii 홈브류 채널에서 KWCE Channel Installer를 엽니다. 리모컨으로 타일을 가리키고 A를 누르거나 방향키로 고릅니다.
   - 채널: +(START) → 1(전체 설치)
   - 게임큐브·DVD: -(GC L) → 1 또는 2, 그다음 RESET을 누른 채 전원을 켜서 Priiloader → System Menu Hacks에서 KWCE 항목을 켜고 저장
   - (선택, 1.0.10+) Wii 설정 데이터 관리의 게임큐브 그림: -(GC L) → +(START) → 1. 시스템 메뉴 파일 하나를 테마처럼 바꾸며 Priiloader가 있을 때만 진행, 같은 화면의 2로 되돌리기
3. 연결 오류(NEWS000006 등)가 나면 [sntp](https://oscwii.org/library/app/sntp)로 Wii 시계를 맞추세요(시간대 UTC+9).

되돌리기: 설치 도구 +(START) → 2(전체 복원), 게임큐브 그림을 넣었다면 -(GC L) → +(START) → 2, Priiloader에서 KWCE 항목 끄고 저장. 자세한 내용은 zip 안의 `README-ko.txt`.

## 주의

베타입니다. 한 대의 국내판 Wii에서만 시험했습니다. 사용에 따른 책임은 사용자에게 있습니다. 비공식 팬 프로젝트이며 닌텐도·WiiLink와 관계없습니다.

## 라이선스

KWCE 코드는 GPL-3.0(`LICENSE`). 포함된 구성 요소(libWiiPy, WiiMC 포크, WiiLink Set Personal Data 포크, Noto Sans KR 등)의 라이선스와 전체 대응 소스는 릴리스의 `KWCE-source-…zip`에 있습니다. 온라인 서비스는 WiiLink 팀 덕분입니다.
