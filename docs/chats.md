# 채팅 나누기 (12/6)

채팅은 서로의 대화를 볼 수 없다. **저장소가 공용 기억**이다. 새 채팅은 `CLAUDE.md`를 읽고 시작하고, 끝날 때 `docs/handoff.md`에 남긴다. 메인 채팅이 그것을 모아 `CLAUDE.md`와 진행판에 반영한다.

## 채팅 5개
| 채팅 | 맡는 일 | 고치는 파일 |
|---|---|---|
| **메인** | 일정 확인, 진행판 ↔ roadmap 맞추기, 결정 기록, `handoff.md` 반영, 어느 채팅에서 할지 정해 주기 | `CLAUDE.md`, `docs/roadmap.md`, 진행판 DB, `docs/handoff.md`(비우기) |
| **기구·CAD** | 실측 반영, 센서 바·홀더·진동 홀더·뒤판·v2 고정형 모델, 출력 문제 | `cad/`, `docs/design-notes.md` 4장 |
| **펌웨어·배선** | 업로드·배선 문제, 코드 수정, 사라진 물체 경고·바닥 거르기 구현 도움 | `firmware/`, `tools/`, `docs/wiring.md`, `docs/esp32.md` 1·2·4장, `docs/parts.md` |
| **실험·데이터** | 실험 절차, 분석 시트, 검산, 교과 탐구(물리·생명·미적분) 분석 도움 | `docs/experiments.md`, `docs/esp32.md` 3장, 분석 시트, `data/` |
| **보고서·생기부** | 설계 일지 정리, 활동 보고서, 과목별 탐구 보고서, 발표 자료, 세특 정리 | `docs/log/`, `docs/report/` |

- 다른 채팅의 파일을 고쳐야 하면 고치지 말고 `handoff.md`에 "○○ 채팅에서 할 것"으로 남긴다. 아주 작은 수정(오타, 링크)은 직접 해도 된다.
- 로드맵 체크박스는 어느 채팅이든 체크할 수 있다. 문장을 바꾸거나 항목을 더하는 것은 메인이 한다.
- 한 채팅이 너무 길어지면(요약이 일어나면) 같은 역할로 새 채팅을 연다.

## 모든 채팅의 규칙
1. **시작:** `git pull origin claude/tactile-feedback-device-f7zkgq` → `CLAUDE.md`, 이 파일, `docs/handoff.md`를 읽는다.
2. **올리기 전:** 다시 `git pull --rebase origin claude/tactile-feedback-device-f7zkgq` 하고 올린다. 충돌이 나면 덮어쓰지 말고 두 내용을 합친다.
3. **끝:** `docs/handoff.md` 맨 아래에 남긴다 (아래 양식). 결정이 없었으면 "결정 없음"으로 쓴다.

## 새 채팅 첫 메시지 (복사해서 쓴다)
메인:
```
너는 Space-to-Touch 메인 채팅이야. docs/chats.md의 메인 역할대로 해 줘.
handoff.md를 반영하고, 진행판과 roadmap을 맞추고, 오늘 할 일과 밀린 일을 알려 줘.
```
영역 채팅 (○○에 기구·CAD / 펌웨어·배선 / 실험·데이터 / 보고서·생기부):
```
너는 Space-to-Touch ○○ 채팅이야. docs/chats.md의 ○○ 역할대로 해 줘.
오늘 할 일: (여기에 쓴다)
```
