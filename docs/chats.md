# 채팅 나누기 (12/6)

채팅은 서로의 대화를 볼 수 없다. **저장소가 공용 기억**이다. 영역 채팅은 끝날 때 `docs/handoff/`에 파일을 남기고, 메인 채팅이 그것을 모아 `CLAUDE.md`·`docs/decisions.md`·`docs/roadmap.md`·진행판에 반영한다.

## 채팅 5개
| 채팅 | 맡는 일 | 고치는 파일 |
|---|---|---|
| **메인** | 일정 확인, 진행판 ↔ roadmap 맞추기, 결정 기록, handoff 반영, 어느 채팅에서 할지 정해 주기, 작은 일 바로 하기 | `CLAUDE.md`, `docs/decisions.md`, `docs/roadmap.md`, 진행판 DB, 구매 내역 시트·xlsx, `docs/handoff/`(반영 후 지우기) |
| **기구·CAD** | 실측 반영, 센서 바·홀더·진동 홀더·뒤판·v2 고정형 모델, 출력 문제 | `cad/`, `docs/design-notes.md` 4장 |
| **펌웨어·배선** | 업로드·배선 문제, 코드 수정, 사라진 물체 경고·바닥 거르기 구현 도움 | `firmware/`, `tools/`, `docs/wiring.md`, `docs/esp32.md` 1·2·4장, `docs/parts.md` |
| **실험·데이터** | 실험 절차, 분석 시트, 검산, 교과 탐구(물리·생명·미적분) 분석 도움 | `docs/experiments.md`, `docs/esp32.md` 3장, 분석 시트 8개, `data/` |
| **보고서·생기부** | 설계 일지 정리, 활동 보고서, 과목별 탐구 보고서, 발표 자료, 세특 정리 | `docs/log/`, `docs/report/` |

## 경계에 걸친 일
| 일 | 누가 |
|---|---|
| 실측값 | 메인이 사용자에게 묻고 handoff로 기구·CAD에 넘긴다. 기구·CAD가 모델에 반영한다. |
| 사라진 물체 경고 (6단계 ⭐미적분, `experiments.md` 12번) | 구현 도움은 펌웨어·배선, 데이터 분석은 실험·데이터. 학생이 직접 구현한다. |
| 바닥 거르기 (7단계) | 구현은 펌웨어·배선, 효과 측정은 실험·데이터 |
| 감지 영역·최적 각도 실험 (`experiments.md` 10·13번) | 실험·데이터가 하고, 결과(각도·위치)를 handoff로 기구·CAD에 넘긴다 |
| 모터 착용 위치·간격 (생명 실험 결과) | 실험·데이터가 결과를 내고, 홀더 수정은 기구·CAD |
| 실험 중 펌웨어 출력 형식 변경 | 펌웨어·배선이 고치고, 시트 열이 바뀌면 실험·데이터에 넘긴다 |
| `docs/esp32.md` | 1·2·4장은 펌웨어·배선, 3장(시트)은 실험·데이터 |
| 결과 → 보고서 문장 | 실험·데이터는 숫자와 그래프까지, 문장은 보고서·생기부. 결과가 없으면 문장을 쓰지 않는다. |

## 모든 채팅의 규칙
1. **시작:** `git pull origin claude/tactile-feedback-device-f7zkgq` → `CLAUDE.md`와 이 파일을 읽는다. 필요하면 `docs/decisions.md`의 관련 장을 읽는다.
2. **영역 채팅은 일정 확인·진행판 동기화·실측 묻기를 하지 않는다.** 그건 메인이 한다. 첫 메시지로 받은 일부터 한다.
3. **다른 채팅의 파일**을 고쳐야 하면 고치지 말고 handoff에 "○○ 채팅에서 할 것"으로 남긴다. 아주 작은 수정(오타, 링크)은 직접 해도 된다.
4. **할 일을 끝내면** roadmap 체크박스를 직접 체크하지 말고 handoff의 "끝난 할 일"에 적는다. 진행판 DB가 기준이라 roadmap만 체크하면 다음 동기화 때 지워질 수 있다. 메인이 진행판과 roadmap을 같이 고친다.
5. **git 밖의 변경**(Google 시트·드라이브·진행판)은 저장소에 흔적이 없다. 바꾼 **즉시** handoff의 "git 밖에서 바꾼 것"에 적고 올린다.
6. **올리기 전:** `git pull --rebase origin claude/tactile-feedback-device-f7zkgq` 하고 올린다. 충돌이 나면 덮어쓰지 말고 두 내용을 합친다.
7. **handoff는 그때그때 쓴다 (사용자가 "마무리"라고 하지 않아도).** 영역 채팅은 커밋할 때마다, 또는 무언가 정하거나 끝냈을 때마다 그 채팅의 오늘 handoff 파일(`docs/handoff/MM-DD-영역.md`)을 만들거나 고쳐서 **같은 커밋에** 넣고 바로 올린다. 대화로만 정한 것도 정한 즉시 적어 올린다. 그래서 채팅이 언제 끝나도 기록이 남아 있다. 양식은 `docs/handoff/README.md`. 메인 채팅은 남기지 않고 직접 반영한다.
8. 채팅이 길어지면 먼저 `/compact`로 요약해 이어 간다. 요약이 두 번 넘게 쌓이면 같은 역할로 새 채팅을 연다. 메인은 compact나 새 채팅 전에 `CLAUDE.md` "지금 상태"를 최신으로 고친다 (12/15 변경).

## 메인 채팅만 하는 일
**시작할 때 (순서대로):**
1. `docs/handoff/`의 파일을 읽고 반영한 뒤 지운다.
2. **빠진 것 찾기:** `docs/handoff/README.md`의 "마지막 반영 커밋"부터 `git log --stat <커밋>..HEAD`를 본다. handoff에 없는 변경(영역 채팅이 기록을 빠뜨린 것)이 있으면 커밋 내용을 보고 같이 반영한다. git 밖 변경은 커밋에 안 보이므로 오늘 쓴 시트가 있으면 사용자에게 한 번 묻는다. 끝나면 "마지막 반영 커밋"을 지금 HEAD로 고친다.
3. 진행판 DB의 `tasks`를 읽어 `docs/roadmap.md` 체크박스에 옮긴다 (아래 "진행판").
4. Google 시트 [Space-to-Touch 평일 일정](https://docs.google.com/spreadsheets/d/1Vfg5AnKIyDpC0D3kTLoxCZ8oy8R2hynQFIkXf1aQO0Y/edit)를 읽고 (일정의 기준, 사용자가 고친다) 오늘 할 일과 밀린 일을 알려 준다. 날짜가 바뀌었으면 roadmap 표와 위젯 `data.json`에 옮긴다. 영역 채팅의 handoff로 끝난 일은 시트 상태를 "완료"로 바꾼다.
5. 12/16 이후이고 실측값을 아직 못 받았으면 재었는지 묻는다 (`CLAUDE.md` "지금 상태").

**작은 일은 메인에서 바로 한다.** 파일 하나, 몇 줄 정도면 영역 채팅을 열지 않는다. 그 영역 문서를 고쳤으면 커밋 메시지에 남긴다. 긴 작업(모델 다시 만들기, 펌웨어 기능 추가, 시트 새로 만들기, 보고서 쓰기)은 영역 채팅으로 보낸다.

## 진행판 (Artifact)
- 링크: https://claude.ai/artifact/6FQgMdCzBTvjgwHaMFwMRJ (사용자 소유, 비공개)
- 두 가지 보기: **작업 순서대로**(단계별) / **분야별**(부품·센서·진동 모터·기구·통합·교과 탐구·보고서). 날짜와 기한은 표시하지 않는다.
- 내용은 Artifact DB에 있다: `stages`(작업 순서 단계), `areas`(분야), `tasks`(할 일: `stage`, `area`, `subject`, `done`, `doneAt`), `decisions`(실험으로 정할 것), `meta/project`(교과 질문).
- 사용자가 진행판에서 체크한다. 그래서 체크 상태는 **진행판 DB가 기준**이다. 메인은 시작할 때 DB의 `tasks`를 읽어 roadmap에 옮긴다.
- **iPhone 위젯** (12/15, 선생님 휴대폰): https://claude.ai/artifact/AZng48Woqb59K7s7KebdWn (slug `4d76321e-869b-4dbd-8f63-5aca2a454e2f`). 진행률·단계별(`stages`)·다음 할 일 3개(`next`)·기다리는 것(`wait`)을 보여 준다. 진행판 DB를 직접 읽지 못하므로, 메인은 동기화할 때마다 위젯의 `data.json`만 새로 올린다 (iphone-widget-builder 스킬의 "chat" 갱신 방법: data.json만 고쳐 check.mjs → publish_files로 그 파일 하나).
- 반대로 roadmap 항목이 바뀌거나 결정이 나면(`decisions`의 `status: "decided"`, `result`) DB도 같이 고친다. 할 일 문장은 roadmap과 DB가 같게 유지한다.

## 새 채팅 첫 메시지 (복사해서 쓴다)
메인:
```
너는 Space-to-Touch 메인 채팅이야. docs/chats.md의 메인 역할대로 해 줘.
handoff를 반영하고, 진행판과 roadmap을 맞추고, 오늘 할 일과 밀린 일을 알려 줘.
```
영역 채팅 (○○에 기구·CAD / 펌웨어·배선 / 실험·데이터 / 보고서·생기부):
```
너는 Space-to-Touch ○○ 채팅이야. docs/chats.md의 ○○ 역할대로 해 줘.
오늘 할 일: (여기에 쓴다)
```
