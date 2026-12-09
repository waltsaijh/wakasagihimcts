# agents.md — wakasagihime（暗棋 MCTS agent）專案現況

TCG 2026 HW2（Tsan-sheng Hsu 的課）：用 Monte-Carlo Tree Search 實作中國暗棋（CDC / Banqi）agent，名稱 `wakasagihime`。
**HW2 目前只處理明棋（所有子都已翻開），不處理翻棋。**

最後更新：2026-12-09。

---

## 1. 與使用者協作的規則（必讀）

- **一律用繁體中文回覆。**
- **只有被明確要求才修改檔案。** 「檢查」「看一下」「討論」只做分析和說明，不動檔案。
- **`wakasagihime/lib/*` 不能修改**（課程提供的函式庫）。
- **重構只搬使用者點名的項目**，「我指 X」就是完整清單。
- 「看起來像是…」多半指**簡報（slides）或規格**，不是程式碼；先確認對象，別拿實驗去反駁。
- **每步只給 5 秒（作業規定）**。
- **不要自行啟動或停止長時間（數小時）的自動化實驗。** 「看你的估計」只給估計；要跑要等明確同意。對短指令（例如「關」「好」）不要做破壞性判斷，意思不明先確認。
- 回報背景 shell / tmux 的數量要**如實**，不再需要的 waiter shell 不要留著。
- **commit 規則**：不加 `Co-Authored-By`、不寫 description/body、一行、全小寫、用分號分隔，例如 `early playout termination; ucb-allocated expansion budget; ...`。參考過去的 commit。
- 對外部服務**不要帶入使用者的個人資訊**。
- 對戰結果的判斷要用**足夠的局數**：同一個程式打自己 40 局曾得 38.8%，100 局以下只能看出大差距。

## 2. 目錄結構

```
tcg_2026_hw2/
├── agents.md                       # 本檔
├── wakasagihime/                   # agent 本體
│   ├── wakasagihime.cpp            # main：讀盤面、搜尋、輸出走步
│   ├── makefile / sources.mk       # sources.mk 內的 ADD_SOURCES = src/tree.cpp src/mcts.cpp
│   ├── src/
│   │   ├── mcts.h / mcts.cpp       # 搜尋器 MonteCarloTreeSearcher
│   │   ├── tree.h / tree.cpp       # Node、MCT（樹）
│   │   └── utils.h                 # 計分、狀態、z-test、cannotLose
│   ├── lib/                        # 課程提供，不可改（chess/movegen/cdc/marisa/helper/types）
│   └── board_generator/testcases   # 10 個測試盤面（每行一個 FEN）
├── showdown_script/
│   ├── showdown.py                 # 對戰腳本
│   └── referee_program/referee     # v2 referee（GCC 16 編譯，勿用 make referee 覆蓋）
└── game_client/                    # 連線平台的 client（wakawasabi.pyz，uv 環境）
```

### 建置與執行

在 `wakasagihime/` 下 `make`，實際執行的指令是：

```bash
g++ -o wakasagi -O2 -DCHINESE_ENABLED=1 -march=native wakasagihime.cpp lib/marisa.cpp lib/cdc.cpp lib/chess.cpp lib/movegen.cpp lib/helper.cpp src/tree.cpp src/mcts.cpp
```

- `make referee` 會**覆蓋** `showdown_script/referee_program/referee`（v2 版），不要隨便執行。
- 輸入格式（stdin 每行）：`<FEN> <紅方剩餘ms> <黑方剩餘ms> <無吃子計數>`，例如 `.../... r 5000 0 5`。FEN 小寫是紅、大寫是黑，最後一個欄位是 draw counter。
- 對手回合時 client 會送 time = -9999 的狀態，agent 要略過（`pos.time_left() < 0`）。
- 輸出：`MOVE E2 D2`。

### 對戰

```bash
cd showdown_script
PYTHONUNBUFFERED=1 python3 showdown.py -a1 <agentA> -a2 <agentB> -n <每個盤面的局數> -j 20 -t 5 -s 1
```

- 10 個盤面 × `-n` 局；Agent 1 / 2 輪流執行紅黑。
- 20 核心平行，約 7 分鐘一輪（20 局）：100 局約 35～50 分鐘、200 局約 70～90 分鐘。
- agent 子程序有 `RLIMIT_AS = 400 MB`（記憶體上限）。
- 慣例：用 tmux 跑，輸出導向檔案，跑完 session 自動結束。跑的時候不要同時開 `game_client`（會搶 CPU）。
- 分數 = 勝 + 和 / 2。和棋比例高（約 60%～85%），所以需要很多局。

## 3. 演算法現況

### 搜尋流程（`MonteCarloTreeSearcher::iterate`）

1. **Selection**：從 root 沿 `getBestChild`（UCB-Tuned 最大）往下；就地使用 `tree.rootPos` 做 `do_move`，結束後 `undo_move`。
2. **Expansion**（all ends at once + 簡報的 transition probability 與 visit count 門檻）：節點狀態為 Ongoing、visits ≥ `MIN_EXPANSION_VISITS`、`Node::liveNodes < MAX_NODES`、`getZScore ≥ Z_SCORE_THRESHOLD` 才展開。展開後每個 child 先模擬 `SIMULATIONS_PER_CHILD` 次，再用 UCB 分配額外預算至每個 child 共 `MAX_BUDGET_PER_CHILD` 次。
3. 沒有展開時，在該節點模擬 `SIMULATIONS_PER_CHILD` 次。
4. **Backpropagation**：統計**一律往上傳**（不像簡報只傳已展開節點）；用 pending 欄位累積後一次往上更新。
5. 最後選 **visits 最多**的 child 當走步。

### UCB-Tuned（變異數使用樣本變異數）

```
V      = sampleVariance + VARIANCE_CORRECTION * sqrt(ln N / n)
bonus  = EXPLORATION * sqrt(ln N / n) * sqrt(min(V, MAX_UCB_VARIANCE))
UCB    = mean + bonus
```

等效的 UCT 常數上限是 `EXPLORATION * 0.5`。

### Transition probability（展開門檻）

與「訪問數最多的兄弟」做非劣性檢定：

```
z = (mean_node - mean_best + SCORE_LOSS_TOLERANCE) / SE   >=  Z_SCORE_THRESHOLD
```

等價於「容許落後 = δ − z·SE」。樣本多時趨近 δ，樣本少時 z·SE 的扣分才重要。第一次檢查（n = 20）要讓「一樣好」的節點通過，需 δ ≥ z·σ/√20（σ²≈0.08 時，z=1.282 約需 δ≥0.08）。實測在 δ=0.15 時只擋下約 2%，δ=0.05 時擋下約 77%，但對戰結果都沒有顯著差異。

### Playout

- **偏向吃子**的抽樣：P ∝ exp(K·v)，`PLAYOUT_K = 3`，`CAPTURE_VALUE = {帥1.0, 士0.6, 象0.5, 車0.4, 馬0.3, 炮0.5, 兵0.2}`；不吃子的步權重 100，吃子的步權重 `round(100·exp(K·v))`（帥 2009、士 605、象 448/炮 448、車 332、馬 246、兵 182）。權重表啟動時算一次。
- 終止：無棋可走 → 對方勝（`getLAMIWinner` 只檢查當前行棋方）；`drawCounter ≥ 30` → 和。
- **早期終止（early playout termination）**：`cannotLose(pos, c)`＝c 有一個非炮的子且沒有任何敵子（含炮）能吃它。成立時 playout 直接回傳 `SAFE_SIDE_SCORE = 0.6`（對該方）。只在 playout 開頭與吃子後（`drawCounter == 0`）檢查。
  - 只在 **root 尚未成立**時對該方啟用（`rootSafeRed` / `rootSafeBlack`），否則所有走步拿到同一個固定分數，agent 無法分辨怎麼贏。
  - 「不會輸」成立後永遠成立，且雙方不可能同時成立。
  - 量測：之後的結果 勝 30% / 和 70% / 敗 0%，所以只能當「不會輸」，不能當必勝；可省約 33% 的 playout 步數，每步 sims 平均 +35%（約 51 萬 → 68 萬）。
- 吃子規則（`lib/movegen.cpp`）：帥不能吃兵；兵只能吃兵和帥；炮隔一子吃任何子；其餘吃同階或較低階（含炮與兵）。

### 計分（`getRedScore`，以紅方視角，範圍 [0,1]）

- 紅勝：`0.85 + 0.15 * count(Red)/16`；黑勝：`0.15 * (1 - count(Black)/16)`；和：`0.5`。

### 樹重用（reroot）

- `main` 持有同一個 `MonteCarloTreeSearcher`，每回合：
  1. `tryRerootByReplyMove(pos)`：若 `cannotLose` 旗標與 root 時不同就放棄沿用；否則逐一嘗試 root 的子節點（對手可能的回應），用 `pieces(Red)` / `pieces(Black)` bitboard 與新盤面比對，找到就 `moveRoot` 換根（`parent = nullptr`、`rootPos = pos`）。
  2. 失敗（含第一回合 `tree.root == nullptr`）則 `init(pos)` 重建。
  3. 搜尋約 4 秒（`timeLeft - min(1.0, timeLeft*0.95)`）。
  4. `pos.do_move(move)` 後 `moveRoot(pos, move)` 換成我方走步的節點。
- 旗標改變時必須重建：舊子樹裡的樣本全是舊規則下的 0.6，沒有資訊。整局最多發生一次。
- 只有一個合法步時直接輸出，樹會在下回合因比對不到而重建（安全）。
- 實測沿用比例：第二回合結束時 root visits 平均 +30%（單一盤面 1%～76%，中位數約 26%）。對手是同一個程式，對別的 agent 可能較低。

### 記憶體保護

- `Node::liveNodes`（建構/解構維護）與 `MAX_NODES = 1,500,000`（約 200 MB，上限 400 MB）。超過就不再展開，只模擬。
- 緣由：殘局 playout 極短（接近 30 步和棋、終局節點、早期終止），4 秒可跑到數千萬 sims，單次搜尋能長出數百萬節點；沿用的子樹再疊加就超過 400 MB，出現 `std::bad_alloc`（判負）。換 root 時兄弟節點有正確釋放（已用存活節點數與樹內節點數比對，25 回合相等），不是洩漏。
- 驗證：18 局無 crash，記憶體峰值 205 MB，1,552 次搜尋中 11 次碰到上限。

## 4. 目前的參數（`src/mcts.h`、`src/mcts.cpp`、`src/utils.h`）

| 參數 | 值 | 備註 |
|---|---|---|
| `VARIANCE_CORRECTION` | √2 | UCB1-Tuned 原式，不建議調 |
| `MAX_UCB_VARIANCE` | 0.25 | [0,1] 分數變異數上限，不建議調 |
| `EXPLORATION` | 0.5 | 0.25 vs 0.5 對戰 100 局：0.5 得 46%（不顯著），兩者相近 |
| `SIMULATIONS_PER_CHILD` | 5 | |
| `MAX_BUDGET_PER_CHILD` | 20 | 展開時每個 child 共 20 次，含 UCB 分配的額外預算 |
| `MIN_EXPANSION_VISITS` | 20 | |
| `MAX_NODES` | 1,500,000 | **尚未 commit** |
| `SCORE_LOSS_TOLERANCE` | 0.1 | 0.11 vs 0.15 對戰 100 局：49.5%，無差異 |
| `Z_SCORE_THRESHOLD` | 1.282 | |
| `SAFE_SIDE_SCORE` | 0.6 | 約等於「勝 30% / 和 70%」的期望 |
| `PLAYOUT_K` | 3 | K=3 與 K=10 對戰 40 局 52.5%，無差異 |
| `SCORE_FOR_EXTRA_PIECES` | 0.15 | 勝負計分中子力的權重 |

## 5. 實驗結果摘要（分數 = 勝 + 和/2，皆為 Agent 1 視角）

| 實驗 | 結果 |
|---|---|
| 純隨機 playout 診斷 | 約 94.8% 的 playout 是和棋；root 子節點平均分差約 0.006，接近雜訊 |
| 偏向吃子 playout（對純隨機，50 局） | K=2 63%、K=5 79%、K=10 84% |
| EXPLORATION 對 1.0（40 局，隨機 playout） | 0.5：63.7%、0.25：66.2%、0.1：60% |
| 7038d8d 對 592464b（40 局） | 75%（偏向 playout + 其他改動） |
| AMAF/RAVE 開對關 | 100 局：關 59.5%；**200 局（目前版本）：開啟 43.8%（z≈-3.8）→ 繼續關閉** |
| 展開門檻調參（tolerance、z 的各組合） | 都無顯著差異；100 局確認 51.5% |
| 兄弟比較用信賴下界 vs visits 最多（100 局） | 48.5%，無差異，維持 visits 最多 |
| EXPLORATION 0.5 vs 0.25（100 局） | 46%，不顯著 |
| tolerance 0.11 vs 0.15（100 局，皆含 reroot） | 49.5%，無差異；3 局 bad_alloc |
| reroot 對沒有 reroot（200 局，**含 crash**） | 52.8%（不顯著）；6 局 bad_alloc 全在 reroot 那版；扣掉 crash 約 54.4%。**節點上限修好後尚未重測** |

## 6. 目前的狀態

- **HEAD**：`a494d70 tree reuse across turns; score loss tolerance 0.1`（本機比 `origin/master` 多 1 個 commit，尚未 push；`e93f8ae` 已 push）。**此 commit 有記憶體 crash 的問題。**
- **未 commit**：節點上限（`src/mcts.cpp`、`src/mcts.h`、`src/tree.h`）。
- **untracked**：`game_client/crash.log`（client 連線時 DNS 解析失敗，與 agent 無關，不要 commit）。
- 版本歷史：`4c7e87d` Initial Commit → `5f72be8` basic MCTS with UCB → `0d6ab70` rearrange project structure → `a0e12c0` all-ends-at-once + UCB with variance → `e687759` early-termination → `0b50e4f` game client v2 → `6678132` separate mct & search engine; transition probs → `592464b` AMAF & RAVE、樣本變異數、時間制 → `7038d8d` biased playout、surviving-pieces reward → `e93f8ae` early playout termination 等 → `a494d70` tree reuse。

## 7. 已知問題與待辦

1. **commit 節點上限**（修 crash）。
2. 節點上限修好後，重測 reroot 對沒有 reroot（200 局）。
3. 提早結束的棋力尚未驗證：與「沒有提早結束」對戰 100 局以上，決定 `cannotLose` 的去留。對戰中和棋比例從約 60% 升到 76%～85%，原因未查（可能與提早結束或 reroot 有關）。
4. （建議）提早結束的盤面不要再展開（`iterate` 的展開條件加 `rootSafe` 判斷）：記憶體偏高盤面節點 53 萬 → 21 萬。使用者只同意了節點上限，這項尚未做。
5. 可能的優化（依預期效益）：playout 加防守知識（吃掉貼著帥的卒、避免走到馬上被吃的格子，做成軟權重，不要寫成硬規則）、依兄弟數決定展開門檻、時間用滿（目前 5 秒只用約 4 秒，保留 0.3～0.5 秒即可 +15% sims）、和棋分數梯度、MCTS-Solver（殘局的確定勝負往上傳）、品質獎勵改用子力價值差、Progressive pruning。
6. 清理：`mcts.cpp` 內被註解掉的 AMAF 程式、`#include <cstring>`、`hasConverged`、`wakasagihime.cpp` 的 `MAX_SIMULATIONS`、`utils.h` 的 `PlayerMove`。
7. 想建 Windows `.exe`：需要 `g++-mingw-w64-x86-64`（尚未安裝）；`lib/helper.cpp` 的 `__attribute__((weak, alias))` 在 MinGW 可能無法編譯（lib 不能改）。

## 8. 實作注意事項（踩過的坑）

- 自己寫的測試/量測程式要複製 `wakasagihime.cpp` 裡 `__attribute__((constructor)) prepare()` 的初始化（`PseudoAttacks`、炮的 magic），否則會 segfault。簡單做法是 `#define main agent_main` 後直接 `#include "wakasagihime.cpp"`。
- 量 sims 時用 `time_left = 5000`（實際搜約 4 秒），並避免同時有其他吃 CPU 的程式。
- 以 FEN 建 `Position` 時 `history` 是空的，無法得知「對手上一步」；reroot 要靠比對 bitboard 推回。
- 同一盤面走一步，不同走法的 `pieces(Red)` / `pieces(Black)` 一定不同，所以只比對雙色 bitboard 就足夠。
- `count(Color, PieceType)` 回傳棋子數量（int）；`pieces()` 回傳 bitboard。曾把 `pieces()` 當數量用造成 bug。
- 在 shell 的 `ulimit -v` 底下，被替換成 claude 內建的 `grep` 會因位址空間不足無法啟動；要用 `/usr/bin/grep`。AddressSanitizer 的 agent 無法在 400 MB 限制下執行，要用去掉 `set_limit` 的 `showdown.py` 副本。
- `showdown.py` 的結果段落會列出 `Agent 1/2` 勝場，`did not respond in time` 與 crash 算判負，檢查 log 時要看有沒有 `bad_alloc`。
