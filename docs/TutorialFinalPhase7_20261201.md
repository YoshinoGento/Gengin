# 水路農業：チュートリアル最終検証

2026-12-01。対象は提出候補の見下ろし農場。**進行は条件付き合格、初めて遊ぶ人に伝わるかは未判定。** 今回の目的は29回の指示を作ることではなく、学んだことを自分の畑で使え、失敗・未出品でも正しく次へ進めること。農業ルール、品評会の採点、入力範囲、既存セーブ形式は変えていない。

## 1. 台帳と証拠の読み方

[L01～L29の個票](TutorialAuditPhase7_20261201.md)に判定元、発生・終了・省略条件、優先、実表示例、再確認方法、関連試験・限界を記載。23項目に学習経路あり、3項目は部分対応（品質・サイズ／経営／記録と比較）、3項目は既存画面で代替（天候／再開支援／操作・設定）。29個の習得フラグはない。既読、操作成功、現在必要な警告は別物。二畝目の強制、二度目の病害待ち、優勝を必須にする確認問題は意図的な省略。

以下では「通し」＝隔離農場で同一プロセスによる時計進行、「再現盤」＝指定状態から起動して通常のゲーム操作、「CPU」＝ゲームのSystem/Viewに対する自動試験。「実画面」はゲーム自身が描いたことを意味し、物理入力・初見の人による成功を意味しない。

## 2. 通しと大会の三経路

初期状態は同梱の `campaign_start` を空の検証用保存先に展開。ユーザーの農場を取り込まず、途中のJSON差替え・デバッグ日送りなし。通常Release、同一プロセス、Windows上の自動マウス入力。タイトルから起動し通常の1倍・4倍を使用、11:07:33～11:28:05（JST）、通常終了コード0。[操作ログ](testing/tutorial-phase7/campaign/route.log)。

|経路|確認したこと|結果|
|---|---|---|
|タイトル→独立練習|目的と機器表示、仮置きと実受水、別経路、取水停止と再開、播種直後のニンジンと熟したトマト、かごで収穫|自分の農場へ戻れる。[練習](testing/tutorial-phase7/campaign/04-practice-fresh-carrot.png)|
|自分の畑|任意の別畝を選ぶ、種屋購入、播種、水不足の確認、手給水、成熟・収穫、保護・取り置き|予約は提出に数えられなかった。[本編の畝](testing/tutorial-phase7/campaign/09c-own-sown-bed.png)|
|10日目|実際に育ったニンジンを当日提出|品質58、大きさ0.86倍、45/65点、未入賞。[講評](testing/tutorial-phase7/campaign/actual-ten-result.png)|
|20日目|あえて提出せず期限を終える|未出品・採点なし。終了や進行不能にならず畑へ。[当日の結果](testing/tutorial-phase7/campaign/after-twenty.png)|
|30日目|その後に収穫・確保した別のニンジンを提出|品質69、大きさ1.10倍、57/85点、未入賞。3回の合計102点・D、提出2／未出場1。[シーズン成績](testing/tutorial-phase7/campaign/day30-outcome.png)|
|入賞する再現盤|最終日の候補を受付で手動提出、確定→結果→シーズン成績|最終98/85点、3回合計278点・S。[最終Releaseの動画・14秒](testing/tutorial-phase7/entry-release.mp4)／[結果](testing/tutorial-phase7/checks/final-win.png)|
|未達・未出品の再現盤|最終日に候補を提出する／期限を閉じる別テイク|[未入賞](testing/tutorial-phase7/checks/fixture-failure.png)／[最終未出品](testing/tutorial-phase7/checks/closed-no-entry.png)。未出品を0点の出品と表示しない。|

このゲームで確認できるのは**入賞ラインを満たしたか**で、対戦相手との1位争いではない。最終日の入賞と3大会の合計ランクも別。通常通しで勝っていないことを、入賞再現盤で置き換えない。全作物の入荷・設備配置・拡張・病害治療・講評の全タブを一周で踏んだ、という意味でもない。

**最終ソースでのもう一周**：Debug Layer＋GBVを有効にした実ゲームで11:44:11～11:53:57（JST）、タイトル→練習→自選畝の栽培→通常時計4倍→3回の受付をすべて未提出で閉じる→30日の総括→終了0。日送り・途中のセーブ差替えなし。10・20・30日を別々に通過し、「出品がないため、総合評価はありません」を実画面で確認した。[全経路](testing/tutorial-phase7/checks/final-season-route.log)／[終幕](testing/tutorial-phase7/checks/final-season-no-entries.png)。これは最終ソースの長時間経路であって、通常Releaseで行った45点・57点の出品を診断ビルドでも再現したという意味ではない。

## 3. 例外・入力・人の試験

|ケース|今回の証拠|限界|
|---|---|---|
|スキップ、途中終了、説明前の成功|CPU：experience、input_visibility、bed_meter、exhibition。実画面では練習を終えて自分で別畝を選択|すべての入力機器で中断位置を総当たりしていない|
|Undo／水路変更／対象株消失|CPU：bed_meter、irrigation_intake、intake_restart、mold。同じ畝の古い観測・手給水・予測・植え替えを実灌漑／回復としない。練習では別水路と取水の再開を撮影|本編全作物のUndoを再撮影した結果ではない|
|購入取消／土地拡張の連続|CPU：seed_shop、trade、development、stage_progression。見積と支払いを分離し、次列が有効なら学習済みでも案内、失効なら撤回|通常通しで全見積を買い直してはいない|
|部分駆除・再発／部分回復・再悪化／回復中の別作業|CPU：pest、pest_spread、mold、repellent、runtime_view。経験と現に残る被害を分離|今回の通常通しで全病害を意図的に起こしていない|
|病害＋入荷・開拓／期限＋病害|CPU：runtime_view、stage_progression、contest_presentation。再現盤の期限画面に二つの警告を併記。期限を閉じても治療扱いしない|警告が読めたかは初見試験|
|1・2・4倍／期限前日・当日・翌日／時間復帰|CPU：time_advance、campaign_balance、season_balance、contest_outcome。実画面の通しは主に1・4倍。10・20日の後に再び日が進んだ|2倍だけで30日通したわけではない|
|ロード・新規・Scene遷移／重複通知|CPU：experience、stage_progression、record_book、free_mode、bed_meter。再現盤の読込と隔離した新規開始、タイトル→練習→本編→終幕を実画面で確認|任意の瞬間で保存・電源断・別PCへの移行までは未検証|

[CPU初回28系統](testing/tutorial-phase7/cpu-results.csv)のうち展示台の配置試験が失敗。原因を修正し[再試験8系統](testing/tutorial-phase7/final-rechecks.csv)は全て成功。重複を除く**34系統**で最終的に成功（毎回34系統を再ビルドしたという意味ではない）。[個別ログ](testing/tutorial-phase7/cpu)。18通りのカレンダー進行、27,635通りの展示レイアウト等を含む。CPU試験にある機能を「画面で遊べた」とは数えない。

|提出版の入力範囲（C案）|今回の確認|保証しないこと|
|---|---|---|
|マウス単独|画面上のクリックで練習・自選の畝・購入・収穫・予約・出品・終了まで。ホイールは別の実画面で正負各1ノッチを送信し、かご→種袋→かごを確認|自動Windows入力。人による物理機器試験ではない|
|キーボード単独|マス選択・装備・実行の経路は既存の[対応表](TutorialInputParityReview_20261130.md)、CPUのfield_controls/input_visibility|単独で全シーズンを終えた試験なし|
|マウス＋キーボード|同じ追試でホイールの後にEと右矢印。かご→クワと右隣の未耕作畝への選択移動を確認。[装備の変化](testing/tutorial-phase7/checks/input-strip.png)／[選択結果](testing/tutorial-phase7/checks/mixed-key-step.png)|併用での全期間通し、物理機器の持ち替え・入力こぼれは未検証|
|ゲームパッド|練習・店・一部メニュー。入口に本編の畑仕事ではマウスかキーボードが必要と表示|パッド単独で本編の自由な畝選択を行えるとは案内しない。実パッド未試験|

**初見参加者0名。** [全編用記録票と進行台本](TutorialMeterPlaytest_20261130.md)。目標のみ伝え、「案内なしで自力／ゲーム内ヒントを読んで自力／開発者が助言／未達／未提示」を分ける。まず別畝で育てる、実受水を説明する、予約と当日提出を区別する、講評から次の行動を選ぶ、の4点を観察する。失敗した採点は学習失敗ではない。次の制作判断は、最初に誤解した画面と発言に基づける。

## 4. 発見・修正・責務

|重大度|発生条件・修正前|修正後と根拠|
|---|---|---|
|S：終了時のResource寿命|ゲームの破棄後にもLineDrawerの2 Resource・Root Signature・PSOが外部参照を保持。InfoQueueの警告は既に0で、警告だけでは検出できなかった。クラッシュを観察したわけではない|Frameworkで最後の描画を終えた後、Device破棄前にLineDrawerを明示終了。失敗時も部分初期化を解放、Map/Unmap・借用ポインタ・頂点数をリセット。[修正前](testing/tutorial-phase7/checks/before-live-objects.log)／[修正後](testing/tutorial-phase7/checks/final-field-gbv.log)|
|A：受付の誤説明|予約品がない当日にも「予約した１個を提出できます」と表示|候補の有無をUIが推定せず「時間は停止中。受付で出品の準備状況を確認できます」。[修正前](testing/tutorial-phase6/deadline.png)／[修正後](testing/tutorial-phase7/checks/deadline-after.png)|
|B：収穫時の判読|天候の一行と収穫フィードバックが同じ帯を使い文字が重なる。[通常通し](testing/tutorial-phase7/campaign/season-harvest.png)|収穫などの結果が表示される間だけ天気の行を退避。結果が消えると元に戻る。天候、給水、課題欄は変更なし。晴・雨・予報の非表示と復帰をCPUで検査|
|B：講評の再生操作|展示台の再生ボタンが下段の前回比較と重なる。修正前のexhibition試験で失敗|「もう一度見る」を空きのタブ行へ。再生／スキップの入力と採点はそのまま。[再試験](testing/tutorial-phase7/cpu/final-exhibition.log)|

**収穫の対照実験**：同じ段階制・初日・天候・品質96・248gの成熟ニンジンを同じ手順で収穫。カメラ、詳細表示、保管庫数も同一。[修正前の全画面](testing/tutorial-phase7/checks/harvest-before.png)／[修正後の全画面](testing/tutorial-phase7/checks/harvest-after.png)／[該当部分の左右比較](testing/tutorial-phase7/checks/harvest-side-by-side.png)。途中で試したフリーモードに天候だけ付けた盤面は既存の読込検証に拒否されたため、この比較には使っていない。

本体差分は `project/application/farm/ui/{FarmWeatherView.h,FarmExhibitionView.h,FarmRuntimeLabels.h}`、`tools/generate_farm_runtime_labels.py` と生成アトラス `project/Resources/ui/farm_runtime_menu.png`、`project/engine/3d/LineDrawer.{h,cpp}`、`project/engine/base/Framework.cpp`。検証用のマーカーを `project/application/Game.cpp` に条件付きで置いた。通常Releaseにはコンパイルされない。新しいパネル・通知列・保存フィールド・毎フレームの農地コピーは追加していない。

検証側：`tools/tests/farm_{runtime_view_test,exhibition_test,meter_gpu}.cpp`、`farm_meter_gpu.targets`、`measure_farm_phase7.ps1`、`summarize_farm_phase7.py`、`verify_farm_phase7_clock.ps1`、`watch_farm_phase7.ps1`。[隔離起動・操作補助一式](testing/tutorial-phase7/capture-runner.zip)は作業用の生成先から採取したもの。配布ゲームには同梱不要。

## 5. コードレビュー・DirectX 12

- Game/Sceneは実行順序を管理。採点・解放・病害の実状態はSystemが正本。今回のView修正は既存状態で表示を選ぶだけで、収穫の成否や天気を変更しない。生成ラベルを正本のスクリプトから出力し、同じ枠・同じ寸法のアトラスを使う。採点値をUI用JSONに複写しない。
- `FarmDiseaseLessons.h` は農場の世代・病害の変更番号により集計を再利用し、選択株は範囲確認済みの取得で再評価する。通知の件数分だけ無制限に積むリストや、株への永続生ポインタは使わない。一方、`FarmNextGoalSystem.h` には警告株検索・大会候補確認が残る。システム全体の毎フレーム走査・動的確保がゼロとは言えない。増築時に初めて遅くなるかは大規模な別条件で計測する。
- `FarmRuntimeController.cpp` にはメニュー入力の振り分け、表示組み立て、進行の仲裁が集中している。変更理由の異なる領域であり、全体を単一責務とは評価しない。次に実害が出た表示群から、既存のView/Systemへ小さく分ける。型の追加や29個の購読を先回りして増やす理由はない。
- `LineDrawer::DrawLine` は未Map・頂点上限を確認。停止、再初期化、生成失敗時にバッファと借用Deviceを残さない。今回の修正でDescriptor heap・Pass・Barrier・描画命令を追加していない。既存の直列Direct Queue／フレーム末Fence完了が、Uploadの再利用・終了時解放の前提。別Queueや並列フレーム化をする場合はこの前提ごと見直す。
- **未解決の静的リスク**：`project/engine/base/DirectXCommon.cpp` のCreateFence（183行付近）・Signal・SetEventOnCompletion（フレーム末562行付近）が失敗した場合の分岐が弱く、通常の無限待ちを異常時にも行いうる。デバイス喪失、メモリ不足の故障注入は未試験。別途、失敗を上位へ返し診断付きで安全に起動／描画を中止する小さな改修が必要。通常の終了試験の成功をその代用にしない。
- 通常Releaseと同じプロダクションソースから検証用入口でGameを起動し、Device生成前にDebug Layer＋GBVを有効化。終了後のLive Objectを**独立して**収集。最終の畑・病害経路は1,237フレーム、警告／エラー／捨てられたメッセージ／外部参照の子オブジェクトが全て0。末尾のDevice自身の参照は診断器が意図して保持。すべてのBarrier・Fenceやすべての終了順が証明されたとはしない。
- 最終ソースの長時間再試験は**25,517フレーム、警告0／エラー0／破棄メッセージ0／終了後の生存子オブジェクト0**。[診断ログ](testing/tutorial-phase7/checks/final-season-gbv.log)／[SRV・Texture推定値の60フレームごとの推移](testing/tutorial-phase7/checks/final-season-gbv.csv)。最初の自動操作ツール二重初期化による失敗はゲーム起動前で、この合格回数に含めていない。

## 6. ゲーム全体の性能

Core i7-12650H、GeForce RTX 4060 Laptop GPU、1280×720、通常の見下ろし。Releaseコンパイル・GBVなしの計測用入口。同じGameの更新、3D農場、HUD、ポスト処理を実行。タイトル・遷移・ウォームアップ・スクリーンショットを区間外に置き、安定区間約6秒を各1回、360～361フレーム。各条件の必要な証拠は[数値CSV](testing/tutorial-phase7/scene-performance.csv)・[拡張農場の生データ](testing/tutorial-phase7/p7-end-dense-field-perf/run/full-frame.csv)・[場面画像](testing/tutorial-phase7/p7-end-dense-field-perf/dense-1x.png)。多数の独立反復ではない。

|場面|CPU更新＋描画記録 中央値 ms|GPU全描画 中央値 ms|Frame中央値 / P95 / P99 ms|
|---|---:|---:|---|
|序盤5×4・1倍|0.549|5.018|16.628 / 18.419 / 18.884|
|序盤5×4・4倍|0.551|5.013|16.642 / 17.752 / 18.991|
|拡張5×6・1倍|1.111|5.325|16.621 / 17.076 / 17.252|
|同・4倍|1.167|3.978|16.646 / 17.564 / 18.934|
|大会期限の停止画面|0.955|3.955|16.558 / 17.683 / 19.620|
|受付|0.782|3.940|16.603 / 17.733 / 18.768|
|結果|1.376|3.273|16.538 / 17.058 / 17.786|

拡張盤は水源1、水路12、作物17、害虫2株・水カビ1株。作物、水路、拡張、病害の負荷を同時に含む合成ケース。各要素の単独寄与を示すものではない。特に4倍の方がGPU中央値が小さいことを高速化の証拠にしない。FrameはUpdate開始からDraw戻りまでで、Present/Fence待ちを含み、計測器のフレーム間出力は含まない。GPUはDirect QueueのTimestamp差、CPUから待って取得した経過時間ではない。全条件でSRVは100、DXGIローカル使用量中央値約202 MiB、常駐263～321 MiB、Private約414～422 MiB。SRV数を全種のDescriptor数と解釈しない。

**通常Releaseそのものの追測**：同じ7条件で提出候補EXEを起動し、検証コードを一切組み込まずPIX 2509.25のTiming Captureを対象PIDに接続。各場面でウォームアップ後に3秒指定で採取。プロセス・描画スレッド・Direct Queueを照合し、先頭末尾の各10件を除外した。安定中はPostDrawが1フレームにつき1リストを送信する。ここでは隣り合う送信の間に記録されたDrawInstancedとDrawIndexedInstancedの**実呼び出し**を集計し、Copy/Dispatchは含めない。中央値と範囲を[通常ReleaseのPIX計測CSV](testing/tutorial-phase7/retail-pix.csv)に保存。診断器が数える三角形とは異なる。

|通常Release・GBVなし|サンプル|Draw Call中央値|描画リスト送信間隔 P50 / P95 / P99 ms|
|---|---:|---:|---|
|序盤1倍／4倍|182／184|307／307|16.729 / 18.467 / 19.639、16.657 / 17.601 / 18.690|
|拡張1倍／4倍|188／186|1,294／1,353|16.669 / 17.448 / 19.329、16.657 / 17.332 / 18.750|
|大会期限|188|682|16.667 / 19.564 / 21.063|
|受付|187|727|16.695 / 19.590 / 20.828|
|結果|184|69|16.671 / 17.514 / 18.473|

同じバイナリでもPIX採取自体には負荷がある。送信間隔はディスプレイへの実表示間隔ではなく、Direct Queueの実行区間もShaderだけの処理時間ではない。計測器付きReleaseの値と差し引かない。拡張で実際に描画回数が増えるため、さらに規模を広げる前に、作物・水路・HUDのどのPassが増えたかを代表フレームで確認する。ただちにバッチ化の全面改修はしない。OSからの[通常Releaseメモリ試料](testing/tutorial-phase7/campaign/early4x-memory.json)も別採取した。PresentMonでは有効なCSVを得られず、PIX GPU Captureの後付けは[PIXTOOL17](testing/tutorial-phase7/checks/pix-attempt.log)。**Overdraw、各PassのDraw Call内訳、他PC、1080p、長時間のP99は未計測**。特に「期限＋病害」の同時表示は機能確認済みだが、上表の大会期限は病害なし。1～2msの差をチュートリアル単独の負荷差と解釈しない。

同じ条件を追測するには起動補助のTakeを `p7-retailtrace-<新しい名前>` とし、`capture.ps1 -Take <名> -Profile early|dense|deadline` のいずれかを使う。生のTiming Captureはシステム全体のメタデータも含むため提出素材に含めない。`tools/tests/inspect_farm_phase7_pix.py` が対象プロセスの数値のみ書き出す。PIX内部フォーマットを恒久APIとは扱わず、この版のマーカーの長さ・ラベル・時刻・ETW損失を検査する。[拡張の計測区間](testing/tutorial-phase7/checks/retail-pix-dense-route.log)

## 7. ビルド・再現・提出判断

|用途|SHA-256（当時保存した実行ファイル）|
|---|---|
|通常時計の長時間通し：当日文言修正後、最終のHUD・解放修正前|`5DEC73057D580E27B6EBC9FBD159D152000B08CE91C53E42EBB0A498576D9572`|
|最終候補 `CG2_00_01.exe`、Release x64|`5D506DC06D67B985162C4A4E999720DA0AE0EEEE72F371145117E82395D570AD`|
|同ソースの診断・性能用 `FarmMeterGpuCheck.exe`（入口・計測フックが異なる）|`7FAFA9490D5E8BE74B8D888E055459F48D94F92ECAD5DCCB8F6A83AB301BE73D`|

再現用リソース・実行ファイルは試験ごとに空の作業ディレクトリへコピーし、SHAを照合して起動する。開発者の本編セーブでは走らせない。操作補助ZIPはプロジェクト直下の `generated/tutorial_meter_phase1/` に置く想定。新規のTake名で最初に `prepare.ps1 -Take <name>`（素材のみ）、次に `prepare.ps1 -Take <name> -ReleaseExe <exe> -SHA256 <sha>`（実行版の指定）、最後に `capture.ps1 -Take <name> -Fair -FinalSubmission` で最終提出の再現盤。時計診断の画像照合には `campaign/{day30,day30-outcome,after-twenty,season-ten}.png` の4枚を同作業ディレクトリの `p7-live/frames/` に置く。時刻通過や自動クリックの成功は最終結果画面と対にして評価する。

**提出判断**：通常の学習・大会進行は次の提出準備に進める。初見の人に分かりやすい、全機器で完走できる、全GPUで60fps、という主張は保留。提出前はまず、物理ホイールを含む入力と初見観察を同じ候補版で行う。人が止まった箇所だけを既存UIで直す。描画は密集農場をPass別に分析し、異常終了時のFence待ちを別途検証する。29項目を強制したり、新しいパネルを増やしたりする理由はない。

## 参考にした一次資料

- 指示どおりの作業を再現できることと、自由に別の畑を選べることを分けた。[Factorio開発者 FFF #261](https://direct.factorio.com/blog/post/fff-261)
- 人の理解は助言しない観察で評価し、ボタン名を教える台本にしない。[Usability Testing 101](https://www.nngroup.com/articles/usability-testing-101/)／[テスト目標とシナリオ](https://www.nngroup.com/articles/ux-research-goals-to-scenarios/)
- 予約・期限・実提出を独立に確認し、実行できない操作を全員への次目標にしない。[Microsoft XAG 109](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/109)
- GPU CaptureとTimingの対象を区別し、リソース所有者の残留は終了時に別検出した。[PIX GPU Captures](https://learn.microsoft.com/en-us/windows/pix/gpu-captures/gpu-captures-overview)／[ReportLiveDeviceObjects](https://learn.microsoft.com/en-us/windows/win32/api/d3d12sdklayers/nf-d3d12sdklayers-id3d12debugdevice-reportlivedeviceobjects)／[QueryVideoMemoryInfo](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/nf-dxgi1_4-idxgiadapter3-queryvideomemoryinfo)
