# 基礎チュートリアル Phase 2：練習を自分の畑に持ち帰る

対象は学習台帳29項目のうち次の9項目の基礎部分。入力方式はC案のまま。本人の理解をゲームが認定する機能、学習のセーブ項目、新しい画面は追加していない。

|台帳|プレイヤーが実際にすること|案内を進める根拠・限界|
|---|---|---|
|L01 目的・機器|モードの目標と対応機器を読んで、練習か本編を選ぶ|入口にいる間は表示。読んだか、理解したかは推定しない|
|L02 道具と畝|ホイール・道具列、キー、練習パッドの既存操作で持ち替える|選んだだけでは作業成功にしない。機器別の操作行は従来のもの|
|L03 耕作|クワで種をまける土を作る|最初の枠以外でも、本物の耕作に成功すれば進む|
|L04 購入・保管|本編の店で見積を確認し購入。種袋の在庫を見る|購入結果の品種を使用。見積、取消、失敗は購入ではない。収穫物の保管庫とは別|
|L05 播種・自選|隔離練習では実際にニンジンをまく。本編では購入後、道具と畝を自分で選ぶ|補助でまいた成功と、種袋・対象を明示選択してまいた成功を区別。二畝目は必須ではない|
|L06 土の水分|植える前／収穫した跡地に焦点を合わせ、内側の輪を見る|対象に実際のメーターが描けた場合だけ凡例。ホバーしただけで習得にしない|
|L07 給水|練習では自分でまいた畝に水やり。過湿見本とは比較だけでよい|必要な道具で給水成功。即座に増えるのは水分。本編では既存の給水助言が優先|
|L12 成長と完熟|生育中・過湿の株、播種直後のニンジン、完熟トマトを見比べる|成長目盛りと収穫可否は実判定。満杯はあえて起こさず、箱の印は終了時の説明。満杯の本編実画面は今回未撮影|
|L14 収穫と行き先|かごで完熟株を採る。跡地の外周が消える|練習在庫への格納が成功して初めて進む。本編の収穫・格納表示は既存機能。練習のトマトは本編へ移さない|

## 処理と責務

入口 → 既存の水路プレビュー・接続・実給水 → 隔離盤で「耕す → まく → まいた畝に水をやる」。収穫はこの順序の前でも途中でも可。一度成功すれば重複要求しない。最後に格納先と満杯時の印を表示し、本人が畑へ戻るまで読める。完了後の帰還では既存の取水・最初の畝・店へ案内。途中終了は練習を破棄して本来の開始演出へ。通常の農場は練習中に消費しない。

- `FarmCanalLessonSystem.{h,cpp}`：隔離盤面・農具・在庫を所有。作業許可は既存の `ApplyToolDetailed`、次の課題は作業の成功で更新する。水路の流入だけは時間で進む。農作業で成長を早送りしない。
- `FarmSowingLesson.h`（新規）：本編の農場世代に紐づく固定長の品種別記録。支払い成功、練習外の播種成功、補助なしの播種を区別。Undoで植物は消えても、一度できた操作をやり直させない。世代変更・初期化では記録も破棄する。作物のポインタや購読を保持しない。
- `FarmRuntimeController.{h,cpp}`、`FarmRuntimeCanalLesson.cpp`、`FarmRuntimeHotbar.cpp`、`GamePlaySessionSystem.cpp`：通常の操作・決済・対象選択の結果を渡す。案内用の自動選択は本人の選択として渡さない。マウス・キーでは購入後に通常畑へ、パッドの既存補助は維持する。練習を飛ばしても解放条件は変わらない。
- `FarmRuntimeForecast.cpp`：Phase 1.5の `ReadBedMeter` と衝突回避を再利用。メーターを置けた同じ畝の値で上部の凡例を選ぶ。農場・満杯・成熟の再計算なし。`FarmPlayFlowView.h`、`FarmCanalLessonView.h`、`FarmNextGoalView.h` は文言・配置のみ。誤操作はタイトル側に短く出し、課題と入力方法は残す。
- `tools/generate_farm_runtime_labels.py` → `FarmRuntimeLabels.h` と `Resources/ui/farm_runtime_menu.png` を一緒に生成。既存atlas・Sprite・UIキューを使用。新しいDescriptor・Pass・常駐パネル・イベントバス・JSON設定は不要。Game・Scene・保存形式・作物データ・大会ルールは変更なし。

新しいヘッダーは `project/CG2_00_01.vcxproj` と対応する `.filters` に登録。自動試験で変更したのは `tools/tests/farm_bed_meter_test.cpp`、`farm_irrigation_intake_test.cpp`、`farm_runtime_view_test.cpp`。撮影の追試にはローカルの `generated/tutorial_meter_phase1/capture.ps1 -Take <隔離コピー名> -Phase2` を使う。ホイール・途中終了の別経路は `-EarlyExit`。既存セーブのあるコピーでは実行しない。

## 設計判断

「指定された二畝目をまく」は自立の証拠にならない。買い物後は元の畝も別の畝も正解にし、画面を読んで成功したかは人の観察と分離した。練習盤は育成時間を短縮する代わりに、異なる状態の本物の株を並べた。実際に長期間育てた技能を認定するものではない。説明を表示すること、決済・播種の成功、機器を選んだ人が理解できたことは別である。

既存欄に現在の課題を残す理由は [Microsoft XAG 109](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/109)、意図しない選択枠移動をなくす理由は [XAG 114](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/114) に沿う。[Factorio 開発記 #361](https://www.factorio.com/blog/post/fff-361) の行動に応じたヒントから、経験した行為を再要求しない部分だけを採用した。百科事典やモーダルを移植しない。Timberborn・GDC・Robloxの調査との対応は[既存レビュー](TutorialDesignReview_20261130.md)にある。

## 検証と再現

1. x64 Releaseでタイトルから新規の1日目へ。「はじめての畑で練習する」。水路を接続し、実際に水が届いてから畑仕事へ。畝を耕す前にホイールを上へ1段動かし、かごでトマトを先に採る順序も可能。
2. 通常経路では、元の畝に水をやっても選択が移動しない。トマトを見つけて収穫し、自分の畑に戻る。畝・店へ進み種1個を決済。「畑に戻ってまく」直後のクワ、種袋1個、通常の道具列を確認。元の畝とは別の場所でクワを使い、ニンジンの袋を選び、その場所にまく。
3. 自動CPU試験：`run_farm_bed_meter_test.cmd`（作業順、失敗／先行成功、別畝、過湿、成熟、Undo・世代変更）、`run_farm_irrigation_intake_test.cmd`（プレビュー取消・店への受け渡し）、`run_farm_runtime_view_test.cmd`（3機器の課題・誤操作・入口・ヒット範囲）、`run_farm_seed_shop_test.cmd`（見積・取消・二重決済）、`run_farm_crop_size_document_test.cmd`（保存往復・旧形式・不正ロード）。全て合格。最後のものは保存システム単体で、UIでのロード試験ではない。
4. 1280×720、通常カメラ、空の隔離コピーでマウス自動入力。[入口](../generated/tutorial_meter_phase1/phase2-final/frames/01-entry.png)、[播種直後](../generated/tutorial_meter_phase1/phase2-final/frames/04-practice-fresh-carrot.png)、[過湿](../generated/tutorial_meter_phase1/phase2-final/frames/04b-practice-wet.png)、[収穫前](../generated/tutorial_meter_phase1/phase2-final/frames/05-practice-ripe-tomato-before-pick.png)、[収穫後](../generated/tutorial_meter_phase1/phase2-final/frames/06-practice-after-pick.png)、[店から帰還](../generated/tutorial_meter_phase1/phase2-final/frames/09a-return-without-bag.png)、[別畝の播種後](../generated/tutorial_meter_phase1/phase2-final/frames/09c-own-sown-bed.png)。[先行収穫](../generated/tutorial_meter_phase1/phase2-wheel-exit/frames/02b-early-harvest.png)と[途中終了](../generated/tutorial_meter_phase1/phase2-wheel-exit/frames/02c-left-practice.png)はパッド補助の最終修正前、変更していない練習経路を、クリック代用ではなくホイールイベントで検証した。
5. [物理機器・初見テストの記録票](TutorialMeterPlaytest_20261130.md)。物理マウス／キーボード単独／実パッド、他PC・DPI、初見の理解、UIからのUndo・ロード・入口でのスキップは今回の通し実画面試験では未検証。二畝目を試験のために全員に要求しない。

## 描画と安全性

最終Releaseと同一のゲームコードを使う別名の診断版で、練習開始から本編で別畝にまくまで再実行。DirectX 12 Debug Layer＋GPU-Based Validationで1,891フレーム、警告0・エラー0・破棄メッセージ0。[診断ログ](../generated/tutorial_meter_phase1/phase2-final-field-gbv/run/meter-field.log)と[資源の標本](../generated/tutorial_meter_phase1/phase2-final-field-gbv/run/meter-field.csv)。240～1,860フレームの60フレーム間隔の標本ではSRV 100、追跡テクスチャ119,872,256 bytesで一定。プロセス全体のVRAMや瞬間最大値を指すものではない。診断用変更は `tools/tests/farm_meter_gpu.cpp` の隔離実行ディレクトリの認識だけ。

畝番号はGridで検証し、作物参照は確定直後に読み直す。保存するのは番号・世代・列挙型とフラグだけ。UIに渡す値は一時的で、撤去・Undo・再起動後に古い作物へのポインタを保持しない。記録は固定長で、記録更新による毎フレームの動的確保なし。追加の短い文言は既存の描画キューに最大1行（終了時は格納メモも1行）を載せる。atlasは3840×3594、一枚のまま。新規のBarrier・Fence・Upload経路はない。今回のCPU/GPU時間、Draw Callの実差・最大使用量・長時間の寿命安全性は未計測。以前のマイクロ計測値を今回の実績にはしない。

## 次工程の条件

技術面では水路の応用（Phase 3）の小規模準備に進める。ただし初見者が同じ入力機器で本編の種袋・対象を選べるかは未判定。人が過湿株に水を足す、完熟でも箱の意味が分からない、店のあとで詰まる場合は、新しい学習項目で覆わずPhase 2の案内を先に直す。
