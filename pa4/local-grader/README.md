# PA4 로컬 채점기

PA4의 각 step에서 가장 기초적인 항목만 확인하는 채점기다. 실제 채점은 Gradescope에서 훨씬 많은 항목으로 하므로, 여기를 통과했다고 만점이 보장되지는 않는다.

## 준비 (처음 한 번)

```bash
pip3 install --user gradescope-utils      # PA2, PA3에서 했다면 생략
```

## 실행

```bash
cd ~/2026-2-data-engineering/pa4/local-grader
./run_local.sh              # Phase 1 (Step 4-1, 4-2)
./run_local.sh phase2       # Phase 2 (Step 4-3, 4-4)
./run_local.sh all          # 전부
```

- 아직 구현하지 않은 항목은 실패로 표시되고, 그 아래에 이유가 출력된다.
- 항목은 앞의 것 위에 쌓인다. **번호가 작은 항목부터 고친다.**

**Phase 1**

- `pa1/src/pgdirect/`의 C 파일들을 작은 시험 프로그램과 함께 컴파일해 함수를 직접 호출한다. DuckDB 확장을 다시 빌드하지 않으므로 금방 끝난다.
- PostgreSQL은 PA2의 default 빌드(`$PGBASE/pgsql-default`)를 사용한다. 다른 설치본을 쓰려면 `PA4_PG=<설치 경로> ./run_local.sh`로 실행한다.
- 서버와 데이터는 `/tmp/pa4-work` 아래에 따로 만든다. 작업 중인 서버에는 영향이 없다. 경로는 `PA4_WORK`로 바꿀 수 있다.

**Phase 2**

- PostgreSQL 소스 트리(`pa4/PostgreSQL/postgres-18`)를 PA3 로컬 채점기와 같은 방법으로 default, snudbx 두 구성으로 빌드한다. 빌드 폴더도 PA3 로컬 채점기와 같은 곳(`/tmp/pa3-work`)을 사용하므로, 처음 한 번은 몇 분이 걸리고 그 뒤에는 바뀐 파일만 다시 컴파일한다. 다른 트리를 채점하려면 `PA4_PGSRC=<소스 경로>`로 지정한다.
- 서버와 데이터는 `/tmp/pa3-work/run` 아래에 새로 만든다. 작업 중인 서버(`$PGBASE/pgdata`)에는 영향이 없다.
- 파일을 읽는 쪽은 DuckDB가 아니라 Phase 1의 시험 프로그램이다. **자신의 `pgheap_mvcc.c`와 `pgheap_reader.c`로 읽으므로, Phase 1이 먼저 동작해야 한다.** `pgheap_reader.c`의 페이지 락 호출은 로컬 채점기가 확인하지 않는다(3.2는 PostgreSQL 쪽만 본다). Gradescope에서 확인한다.

## 들어 있는 항목

번호는 `<step>.<항목>`이다. 1.x는 Step 4-1, 2.x는 Step 4-2, 3.x는 Step 4-3, 4.x는 Step 4-4.

| Step | 번호 | 확인 내용 |
|---|---|---|
| 공통 | 0.1 | `pgheap_mvcc.c`와 `pgheap_reader.c`가 제공 파일과 함께 컴파일된다 |
| 4-1 | 1.1 | 스냅샷 파일 하나를 읽어 `xmin`, `xmax`, `xip`가 맞다. 없는 파일은 오류다 |
| 4-1 | 1.2 | 두 경계와 목록으로 진행 중 여부를 맞게 답한다 |
| 4-2 | 2.1 | 실제 서버에서 커밋된 XID와 어보트된 XID의 상태를 읽는다 |
| 4-2 | 2.2 | 실제 서버에서 스냅샷으로 읽은 결과가 PostgreSQL의 결과와 같다 (커밋, 어보트, 스냅샷 시점에 진행 중이던 트랜잭션, 스냅샷 뒤의 변경이 섞인 테이블) |
| 4-2 | 2.3 | 성능: hint bit가 없는 200만 행 테이블에서, 스냅샷을 사용한 스캔이 스냅샷 없는 스캔의 5배 이내다. 통과해도 두 시간과 배수가 한 줄로 출력된다 |
| 4-2 | 2.4 | 서로 다른 디렉터리의 커밋 로그 핸들 둘이 상태를 공유하지 않는다 |
| 공통 | 0.2 | (Phase 2) PostgreSQL 트리의 두 구성이 빌드되고, reader가 컴파일된다 |
| 4-3 | 3.1 | 첫 seal 전에는 공개된 스냅샷이 없고, seal 뒤에는 그 스냅샷이 공개된다. `CHECKPOINT` 없이 파일에서 읽은 결과가 맞다 |
| 4-3 | 3.2 | 블록의 페이지 락이 보유된 동안 PostgreSQL이 그 블록을 기록하지 않고 기다린다 |
| 4-4 | 4.1 | 보유한 스냅샷은 `UPDATE`, 새 seal, `VACUUM` 뒤에도 이전 행을 읽는다. 보유가 끝나면 그 파일이 삭제된다 |
