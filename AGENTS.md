# AGENTS.md — wakasagihime（TCG 2026 HW2 暗棋 MCTS agent）

TCG 2026 HW2：用 Monte-Carlo Tree Search 實作中國暗棋（Chinese Dark Chess / Banqi）agent，名稱 `wakasagihime`。
**HW2 只處理明棋（所有子都已翻開），不處理翻棋。每步 5 秒。**

本檔描述 commit `9f803c0`（2026-12-09）時的演算法。

---

## 1. 協作規則

- 一律用繁體中文回覆。
- 只有被明確要求才修改檔案；「檢查 / 看一下 / 討論」只做分析。
- `wakasagihime/lib/*` 是課程提供的函式庫，**不能修改**。
- 重構只搬使用者點名的項目。
- 不要自行啟動長時間實驗（對戰、調參）；「看你的估計」只給估計。短指令意思不明先確認。
- commit：一行、全小寫、分號分隔、不寫 body、不加 Co-Authored-By。
- 不要把使用者個人資訊帶進外部請求或檔案。
- 不要執行 `make referee`，也不要覆蓋 `showdown_script/referee_program/referee`（v2 binary）。
- 不要 commit：`game_client/crash.log`、`tcg_2026_hw2_v2.zip`、`tcg_2026_hw2_v2/`。
- shell 的 `grep`、`ls` 是 wrapper／alias（`ulimit -v` 下會失敗或卡住），用 `/usr/bin/grep`、`/usr/bin/ls`。

## 2. 檔案

```
wakasagihime/
├── wakasagihime.cpp      # main：初始化 lib 表、讀盤面、搜尋、輸出走步
├── sources.mk            # ADD_SOURCES = src/tree.cpp src/mcts.cpp
├── src/
│   ├── tree.h / tree.cpp # Node（統計、快取）、MCT（root + rootPos）
│   ├── mcts.h / mcts.cpp # MonteCarloTreeSearcher：選擇、展開、模擬、回傳、剪枝、reroot、playout
│   └── utils.h           # 子力表、計分、終局判斷
├── lib/                  # 課程提供（chess / movegen / cdc / marisa / helper / types），不可改
└── board_generator/testcases
```

建置：在 `wakasagihime/` 執行 `make`，實際指令為
```
g++ -o wakasagi -O2 -DCHINESE_ENABLED=1 -march=native wakasagihime.cpp lib/marisa.cpp lib/cdc.cpp lib/chess.cpp lib/movegen.cpp lib/helper.cpp src/tree.cpp src/mcts.cpp
```

I/O：stdin 每行 `<FEN> <行棋方 r/b> <紅方剩餘 ms> <黑方剩餘 ms> <無吃子計數>`；FEN 小寫是紅、大寫是黑，第一段是第 1 列（rank 1）。輸出 `MOVE E2 D2`。

## 3. 主迴圈（`wakasagihime.cpp`）

1. `prepare()`（`__attribute__((constructor))`）：建 `SquareDistance`、`PseudoAttacks`（四鄰格）、炮的 magic 表（`init_magic<Cannon>`）。自己寫測試程式時必須複製這段初始化，否則 segfault。
2. 整局共用同一個 `MonteCarloTreeSearcher`（樹跨回合保留）。
3. 每讀一行：
   - `time_left() < 0`（對手回合的狀態）→ 略過。
   - 只有一個合法步 → 直接輸出（樹在下回合會因比對不到而重建）。
   - `tryRerootByReplyMove(pos)` 成功就沿用子樹，否則 `init(pos)` 建新樹。
   - 重複 `iterate()`，直到經過時間 ≥ `time_left/1000 − 0.5` 秒（保留 0.5 秒）。
   - `getBestMove()`：root 未被剪枝的子節點中 **visits 最多**者。
   - `pos.do_move(move)`，`moveRoot(pos, move)` 把我方走步的子節點換成新 root，輸出走步。

## 4. 資料結構（`tree.h` / `tree.cpp`）

`Node` 欄位：
- `player`：走到這個節點的那一方；`move`：走到這個節點的走步。
- `score`、`sumScoreSquared`、`visits`：**以 `player` 視角**累積的分數、分數平方和、模擬次數。
- `expanded`、`pruned`（soft PP 狀態）、`status`（`Unknown / Ongoing / RedWin / BlackWin / Draw`）。
- `pendingRedScore`、`pendingRedSquaredScore`、`pendingVisits`：待往上傳的統計（**紅方視角**）。
- 快取：`sqrtVisits`、`childTotalVisits`（子節點 visits 總和，UCB 的 N）、`sqrtLogChildTotalVisits`、`sampleVariance`。
- `Node::liveNodes`：存活節點數（建構 +1、解構 −1），用於記憶體上限。

`updateScore(redScore, redScoreSquared, n)`：
- `visits += n`
- `score += (player == Red) ? redScore : n − redScore`
- `sumScoreSquared += (player == Red) ? redSq : n − 2·redScore + redSq`（Σ(1−x)² = n − 2Σx + Σx²）
- 若有 parent：`parent->childTotalVisits += n`，更新 `parent->sqrtLogChildTotalVisits = sqrt(ln N)`
- `sqrtVisits = sqrt(visits)`；`sampleVariance = max(0, sumScoreSquared/visits − mean²)`

`mean() = score / visits`。

## 5. 一次迭代（`MonteCarloTreeSearcher::iterate`）

直接在 `tree.rootPos` 上 `do_move`，結束時 `undo_move` 回 root（不複製 Position）。

### 5.1 Selection + Progressive Pruning
從 root 往下，只要節點 `expanded` 且有子節點：
1. `progressivePrune(node)`（§7）
2. `node = getBestChild(node)`：未剪枝子節點中 UCB 最大者
3. `do_move`

到達葉節點後，若 `status == Unknown`，用 `pos.winner()` 設定狀態。

### 5.2 Expansion（visit count 門檻）
條件全部成立才展開：
- `status == Ongoing`
- `visits ≥ MIN_EXPANSION_VISITS`（20）
- `Node::liveNodes < MAX_NODES`（1,500,000；約 200 MB，agent 位址空間上限 400 MB）
- ~~transition probability~~（已註解停用，見 §9）

`expand`：對所有合法步建立子節點（`player = pos.due_up()`）。

### 5.3 Simulation：all-ends-at-once，Implementation II
展開後：
1. 每個子節點：`do_move`、設定 `status = getStatus(pos.winner())`，模擬 `SIMULATIONS_PER_CHILD`（5）次，`updateScore` 自己，`pendScore` 後用 `updateAndPendToParent` 立即更新 parent（讓 parent 的 N 正確），並把 pending 轉移到 parent。
2. 額外預算 = `子節點數 × (MAX_BUDGET_PER_CHILD − SIMULATIONS_PER_CHILD)` = 子節點數 × 15，每次用 `getBestChild`（UCB）挑一個子節點再模擬 5 次，處理方式同上。
3. `backPropagate(node)`：把 node 累積的 pending 一次加到所有祖先。
4. `simulationCount += 20 × 子節點數`。

沒展開時：在葉節點模擬 5 次，`updateScore` + `pendScore` + `backPropagate`，`simulationCount += 5`。

**Backpropagation 一律往上傳**（不像簡報只傳已展開節點的統計）。

### 5.4 UCB1-Tuned（`getUCB`）
```
e     = sqrtLogChildTotalVisits(parent) / sqrtVisits      = sqrt(ln N / n)
V     = sampleVariance + VARIANCE_CORRECTION · e
UCB   = mean + EXPLORATION · e · sqrt(min(V, MAX_UCB_VARIANCE))
```
- `N = parent->childTotalVisits`（未剪枝子節點的 visits 總和），`n` = 子節點 visits。
- `visits == 0` → UCB = +∞。
- `VARIANCE_CORRECTION = √2`、`MAX_UCB_VARIANCE = 0.25`、`EXPLORATION = 0.5`。

## 6. Playout（`simulate` + `pickPlayoutMove`）

### 6.1 `simulate`
- 節點已是終局 → 直接回傳該結果的分數。
- 迴圈：
  - `drawCounter() ≥ 30`（30 步無吃子）→ 和局。
  - 產生合法步；**沒有合法步 → 行棋方輸**（`getLAMIWinner`）。
  - `pickPlayoutMove` 選步、`do_move`。
- 結束時 `undo_move` 回到起點，回傳紅方視角分數。
- 沒有 early playout termination（`cannotLose` 已移除，見 §9）。

### 6.2 `pickPlayoutMove`：帶防守知識的 temperature 抽樣
走法機率 `P(m) ∝ e^(K·v(m))`，`K = PLAYOUT_K = 3`，
```
v(m) = 吃到的子的價值
     − 走動的子的價值   （若 to 是危險格）
     + 走動的子的價值   （若 to 不危險、但 from 是危險格：逃出）
```
- 價值 `CAPTURE_VALUE`：帥 1.0、士 0.6、象 0.5、車 0.4、馬 0.3、炮 0.5、兵 0.2。
- `expGain[t] = e^(K·value[t])` 啟動時算好；權重 = 1 × `expGain[victim]`（吃子）× / ÷ `expGain[mover]`（逃出／走進危險），以 double 累加。
- 抽樣：`r = rng() / 2³² × total`，依序扣權重。

**危險圖（每步算一次，所有候選走法共用）**：
- `canCaptureByWalk[attacker][victim]`：啟動時由 lib 的 `PieceType operator>` 建表；炮那一列全為 `false`（炮靠跳吃）。
- `commonDanger[victim]`：對每種敵方非炮棋種 a（敵方沒有就跳過），`attack = ∪ PseudoAttacks[敵方 a 的位置]`，若 `canCaptureByWalk[a][victim]` 則 OR 進 `commonDanger[victim]`。
- `cannonDanger`：每門敵炮往四個方向掃描（邊界：file 0–7、rank 0–3）：遇到第一個子是炮架；炮架之後的**空格**與**第一個子**都標為危險，標到第一個子停止。炮能吃所有子，所以不分棋種。
- 每個走法：`danger = commonDanger[mover] | cannonDanger`；`danger & to` → 走進危險；否則 `danger & from` → 逃出。

**已知近似**：
- 危險圖用走之前的盤面計算。若 from 本身是敵炮的炮架或位在炮線上，走開後炮線改變，這種情況沒有修正。
- 只看一步：不考慮保護、吃回、連續交換、走進炮與炮架之間使我方子曝光。

**吃子規則**（lib）：帥不能吃兵；兵能吃兵與帥；炮隔一子跳吃任何子；其餘吃同階或較低階。

## 7. Progressive Pruning（soft，`progressivePrune`）

在 selection 經過的每個已展開節點（含 root）上執行：
1. 對每個**未剪枝**子節點：`visits ≥ PP_MIN_VISITS`（1000）且 `SE = sqrt(sampleVariance / visits) < PP_SIGMA_EQUALITY`（0.01）才有資格比較；記下 SE。
2. 有資格者中，`mean − PP_RD·SE` 最大者為 best（`PP_RD = 3.0`）。沒有任何有資格者 → 結束。
3. 其他子節點：
   - 已剪枝：若 `mean + PP_RD·SE ≥ bestLower + PP_UNPRUNE_MARGIN`（0.005）→ `unprune`（hysteresis，避免在門檻附近反覆切換）。
   - 未剪枝且有資格：若 `mean + PP_RD·SE < bestLower` → `prune`。
4. `prune` / `unprune` 呼叫 `applyToAncestors(node, ∓1)`：把該子節點的統計（轉成紅方視角）從 parent 的 `childTotalVisits` 與所有祖先的 score/visits 扣除或加回。被剪的子節點統計凍結（不再被選到）。

被剪的子節點：`getBestChild`、`getBestMove`、`hasConverged` 都會跳過。

## 8. 計分（`utils.h`，紅方視角，[0, 1]）

子力表 `PIECE_VALUE`：帥 7、士 5、象 4、車 5、馬 3、炮 4、兵 1（一方共 54 = `INITIAL_MATERIAL`）。
- 紅勝：`0.8 + 0.2 · 紅方子力 / 54` → [0.8, 1]
- 黑勝：`0.2 · (1 − 黑方子力 / 54)` → [0, 0.2]
- 和：`0.5 + 0.1 · (紅 − 黑)/(紅 + 黑)` → [0.4, 0.6]

`WIN_BASE = 0.8`、`DRAW_RANGE = 0.1`。這是簡報的 quality-based rewards（advanced technique）。

## 9. 停用或移除的技巧

| 技巧 | 狀態 | 原因 |
|---|---|---|
| Transition probability（非劣性 z-test：`(mean − mean_best + 0.1)/SE ≥ 1.282`，對 visits 最多的兄弟） | 程式註解保留（`getZScore`、`nonInferiorityZTest`） | 對戰：δ 從 0.05（擋 77% 展開）到 0.15（擋 2%）都無顯著差異；簡報中它的作用是「只有展開的節點統計才往上傳」，而本程式一律往上傳，只剩延後長子樹的效果，幾乎無作用 |
| Early playout termination（`cannotLose`） | 已移除 | 把「安全」當勝負會截斷真正的勝負判斷，曾在終局造成送子 |
| AMAF / RAVE | 已移除 | 200 局對戰開啟只得 43.8%（z ≈ −3.8） |
| Hard progressive pruning | 改為 soft | 統計非平穩，SE 低估不確定性；實例 `PP4rE/N5e1/3R3n/1ppcp3 b` 中把最佳步 D3-D4（mean 0.531）剪掉，選了 B1-B2（0.433） |

## 10. 參數總表

| 參數 | 值 | 位置 |
|---|---|---|
| `VARIANCE_CORRECTION` | √2 | mcts.h |
| `MAX_UCB_VARIANCE` | 0.25 | mcts.h |
| `EXPLORATION` | 0.5 | mcts.h |
| `SIMULATIONS_PER_CHILD` | 5 | mcts.h |
| `MAX_BUDGET_PER_CHILD` | 20 | mcts.h |
| `MIN_EXPANSION_VISITS` | 20 | mcts.h |
| `MAX_NODES` | 1,500,000 | mcts.h |
| `PP_MIN_VISITS` | 1000 | mcts.h |
| `PP_RD` | 3.0 | mcts.h |
| `PP_SIGMA_EQUALITY` | 0.01 | mcts.h |
| `PP_UNPRUNE_MARGIN` | 0.005 | mcts.h |
| `PLAYOUT_K` | 3 | mcts.cpp |
| `CAPTURE_VALUE` | 1.0 / 0.6 / 0.5 / 0.4 / 0.3 / 0.5 / 0.2 | mcts.cpp |
| `PIECE_VALUE` | 7 / 5 / 4 / 5 / 3 / 4 / 1 | utils.h |
| `WIN_BASE` / `DRAW_RANGE` | 0.8 / 0.1 | utils.h |
| 搜尋時間 | `time_left − 0.5 s` | wakasagihime.cpp |

## 11. 作業要求對照（slide10）

- Progressive pruning：§7（soft，含 hysteresis）
- Visit count（展開門檻）：§5.2
- Temperature（playout 的 e^(K·v) 抽樣）：§6.2
- Advanced technique：quality-based rewards（§8）；另有 all-ends-at-once Implementation II（§5.3）、UCB1-Tuned（§5.4）、tree reuse（§3）

## 12. 實驗與量測紀錄

分數 = 勝 + 和/2。和棋佔 60–85%，需要大量局數；同版本自打 40 局曾得 38.8%。

- 防守 playout：使用者實測輾壓平台的 medium AI。代價是模擬數約為原版的一半（送象局面 87.5 萬 → 約 44–49 萬；`PP2CN1E/NR1C1P2/2n3ce/1ppcpr1n r` 47.7 萬 → 約 18 萬）。playout 分出勝負的比例從約 19–22% 降到 5–7%。
- 每步（ply）cycles（`rdtsc`）：產生合法步 76–112、`getLAMIWinner` 11、`pickPlayoutMove` 156–277（其中危險圖 39–117，有敵炮時較貴）、`do_move` 26–30。原版 `pickPlayoutMove` 約 50–60。剩下的主要成本在權重迴圈（推測是分支預測失敗）。
- Soft PP + hysteresis：送象局面每次搜尋剪 77–135 次、恢復 5–46 次（無 hysteresis 時恢復約 200 次）；帳目（`childTotalVisits` = 未剪枝子節點 visits 總和）驗證一致。
- `PP_SIGMA_EQUALITY` 0.005 vs 0.01（100 局，hard PP）：49.5 : 50.5，無差異。
- EXPLORATION 0.5 vs 0.25（100 局）：46%，不顯著。
- LCB 兄弟比較、tolerance 0.11 vs 0.15、reroot 開關：皆無顯著差異。
- 測試局面 `caPCnNPp/epCcrRrp/EEnNRpeP/kApAPKaP r`：偏向先手（同版本自打 20 局，有勝負的 9 局全是紅勝），比較版本時要輪流執紅黑，不能拿它的勝負當棋力指標。

## 13. 已知問題與可能的改進

- 馬被車盯上時仍選擇「相去突襲」（`PP1CCN1E/N1R2P2/2n3e1/1ppcprcn r`），前幾名分數差距 < 0.005。
- 權重迴圈可改成無分支查表（`factor[mover][toDanger][fromDanger]`）。
- 炮線修正（from 為炮架時用走後盤面重掃）。
- MCTS-Solver / score-bounded MCTS（不在 slide10 內）；slide10 的 hybrid simulation（終局淺層 min-max）。
- 清理：`isThreatened`（未使用）、`hasConverged`（未使用）、`toSquare`（未使用）、`PlayerMove`（未使用）、`MAX_SIMULATIONS`（未使用）。

## 14. 對戰與工具

- 對戰：`cd showdown_script && python3 showdown.py -a1 X -a2 Y -n <每盤局數> -j 20 -t 5 -s 1`；`-c <檔案>` 指定盤面檔（每行 `FEN 行棋方`）。約 7 分鐘 20 局，顏色每局輪流；agent 有 `RLIMIT_AS = 400 MB`。
- `perf` 無法使用（`perf_event_paranoid = 4`），改用 `rdtsc` 在 scratchpad 副本中計時。
- `game_client`：`.venv` 為 Python 3.10，但 `wakawasabi.pyz` 需要 3.12 以上（尚未修）。
- GitHub repo 已改名為 `wakasagihimaster`，舊網址會自動轉址。
