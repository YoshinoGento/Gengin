# Phase 9：本編の操作を、その場で覚える

対象は見下ろしの本編。練習・Phase 8の12秒教材、農業ルール、大会採点、セーブ形式、既存のパッド対応範囲は変更していない。[UI再設計](TutorialPracticalUIReview_20261202.md)／[29項目](TutorialPracticalUICatalog_20261202.md)／[初見試験の台本](TutorialPracticalUIPlaytest_20261202.md)。

## 操作の変更

|区分|以前|今回|
|---|---|---|
|9-A 水路|練習後の一部の案内は指定マスで仮置きと確定を直接実行できた。|マウス・キーでは案内を非モーダルにし、通常の「水路・地形」で施工する。作る場所を固定しない。8秒で入口名、16秒で既存アイコンに輪郭。画面に案内が出ている実時間だけを数える。施工やプレビューだけを給水成功にせず、畝の実受水の案内を別にする。パッドの既存補助は維持。|
|9-B 防カビ剤|店で購入、畑の詳細表示で株を選ぶ、左の散布欄で使用。通常表示の健康な株では入口が見えなかった。|購入後は通常の畑の左に「防カビ剤」と所持数が表示される。押してから散布先を左クリック。キーでは `G` → 矢印 → Enter。押し直し・Esc・農具切替・画面切替で選択解除。詳細表示の既存散布は残す。|
|9-C 種屋|通常の「次：種を買う」は説明のみ。初回専用の案内や詳細表示の店アイコンは別。|開ける時は課題欄の「農業用品店で種を買う」が既存の店を開く。メニューの店名も同じ。品種・数量→見積→支払いは既存のまま。購入結果は店の所持数と畑の種袋で確認できる。|
|9-D 品評会|展示台・保管庫・受付で「取り置き」「候補」「出品」など呼び方が変わる。|「保護した野菜は売らずに残します」「予約済み。まだ提出していません」「提出済み」を区別。予約は取り消せる。提出は当日の受付から行う。小さいボタンは「保護する／保護中」を維持し、意味は近くの説明に置く。|

### 防カビ剤のルールを変えなかった理由

- [FarmSeedShopSystem](../project/application/farm/system/FarmSeedShopSystem.h) の農業用品店で1個40G。作物と別の商品で、種の解放日による購入制限はない。所持数は `FarmEconomySystem::fungicideCount_`。種袋・収穫物とは別。
- [FarmFungicideSystem](../project/application/farm/system/FarmFungicideSystem.h) が未成熟の生育中の株か、発病済みか、予防中か、在庫があるかを判定する。発病後の治療にはならない。株のないマス・収穫可能・発病済み・予防中の株では消費しない。発病前の予兆は既存の予防判定に従う。
- 既存の成功処理で同じ株に20シミュレーション秒の予防を付け、1個だけ減らす。成熟や水分を進めない。保護中に再使用して延長はできない。散布成功時は既存と同じく編集履歴をクリアし、Undoでの払い戻しはしない。セーブ・ロードは在庫と予防残り時間を従来どおり保存し、狙い中の状態は保存しない。
- L22の成立は `Apply` の成功だけ。購入・選択・カーソル・説明の既読は成立扱いしない。強制購入なし。治療の案内はL20・L21の取水停止／過湿改善／回復を使う。

### 選んだ方式

既存農具に混ぜるとホイール順や選択の意味が変わり、散布の意図がないまま消耗品を選びやすくなる。畝の詳細欄だけに置くと既存の操作手順が残る。今回は**既存の散布欄の位置に、在庫がある時だけ出る選択ボタン**を採用。濡れた株を選んだだけで薬は減らない。自動散布、ラジアルメニュー、新規専用パネルは不採用。

[Factorio #261](https://factorio.com/blog/post/fff-261)の操作できない理由の表示と[#361](https://www.factorio.com/blog/post/fff-361)の補助の出し分け、[Roblox Onboarding](https://create.roblox.com/docs/production/game-design/onboarding-techniques#timed-hints)の必要時だけの誘導、[XAG 109](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/109)・[114](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/114)の目的と状態の明示を参考にした。[Stardew Valley公式の施肥表示の修正例](https://www.stardewvalley.net/stardew-valley-1-6-update-full-changelog/)は、農場画面の使用可表示を実ルールと揃える根拠。本作に施肥の条件を移植していない。

## 責務と処理順

- `FarmHomeIntake.h`：水路を案内する既存状態と、他の案内を区別。`FarmRuntimeCanalLesson.cpp`／`FarmRuntimeController.{h,cpp}`：練習後も通常の入力・地形編集を使う。Preview→既存の施工確定→既存の固定更新結果の順。受水がない間は次の操作を強制しない。
- `FarmIrrigationLesson.h`：構造Revision・固定更新Revisionを確かめてから受水を通知。雨・じょうろ・予測は実受水ではない。経験はセッション内に留め、Undoで前の構造に戻っても当時の受水を再表示しない。
- `FarmRuntimeHotbar.cpp`：防カビ剤を狙う入力を通常の道具入力より先に処理。画面内／有効な畑への実入力→既存と同じ `ApplyFungicide`→選択・農場世代・病害Revisionと実使用可否→確定。描画側では散布判定・在庫更新を行わない。
- `FarmFieldActionView.h`／`FarmNextGoalView.h`／`FarmRuntimeUI.{h,cpp}`：短文、状態、実ボタンを表示。輪郭は描いている既存 `Item` の `Rect` を使い、Hitやフォーカス順を変更しない。
- `tools/generate_farm_runtime_labels.py` → `FarmRuntimeLabels.h` と `farm_runtime_menu.png`。新規Textureは作らず既存アトラスを再生成。既存のアトラス検証を通す。

農場のコピーや全マス走査、イベント購読、ターゲットの生ポインタ保存は追加していない。輪郭に使うのは既存Spriteプールの最大4 Quad。描画する各Quadにはプールの独立した要素を使い、座標と入力を共用。新しいHeap／Descriptor／Barrier／Passは不要。現行の直接QueueのFenceとScene解放を維持。ReleaseのCPU/GPU計測とGBVは別に実行する。

## ビルド・撮影・検証

[隔離した試作を起動](../tools/tests/start_phase9_preview.cmd)。撮影用自動入力のないRelease x64と、専用のテスト盤を起動する。元の本編セーブは使わない。撮影は同じ最終ソース・Release設定でリンクした別バイナリの自動操作。通常見下ろし・1280×720で記録し、物理入力や人の学習効果とは区別する。

|実画面|確認内容|
|---|---|
|[畑から店を開く](testing/tutorial-phase9/seed-shop-entry.png)|畝を耕すと課題欄が「農業用品店で種を買う」に変わる。上部の実ボタンを選ぶと店に入る。|
|[防カビ剤を買う・散布する](testing/tutorial-phase9/fungicide.mp4)|[購入](testing/tutorial-phase9/shop-paid.png)で180→100G・0→2個。[株のない畝](testing/tutorial-phase9/application-empty.png)では2個のまま。[1株に散布](testing/tutorial-phase9/fungicide-protected.png)すると予防中・20秒・残り1個。連続試行でも在庫1のまま。[固定更新ログ](testing/tutorial-phase9/qa-items.csv)の最初の散布後は19.9833シミュレーション秒。|
|[仮置きから畝へ水を届ける](testing/tutorial-phase9/canal.mp4)|[通常の仮置き](testing/tutorial-phase9/canal-preview.png)と[実受水](testing/tutorial-phase9/canal-received.png)。[固定更新ログ](testing/tutorial-phase9/qa-receipt.csv)で、最初の実受水 `0.000675`（正規化水分量／固定Step）、雨0、畝11・供給元12。|

CPU回帰：`runtime_view`、`irrigation_intake`、`mold`、`pest`、`bed_meter`、`seed_shop`、`harvest_display`、`contest_outcome`、`field_controls`、`input_visibility`、`water_demo`。店の見積・取消、病株・空き地・成熟株・二重散布・残りゼロ、タイマー・ロード・旧セーブ、複数経路・雨・手給水・Undo、受付／提出済みの画面判定などを個別に確認。最初に品評会の長い保護ラベルが最小文字サイズのチェックに落ちたため、短い「保護」に戻し、既存の説明欄に意味を記載。再試験で通過。

**性能**：RTX 4060 Laptop GPU、1280×720、同一のHUD描画ハーネス。表示なし／あり（輪郭と防カビ剤行の同時表示）、ABBA順、3セット、各セット最初の20フレームを除外、各条件150。値は中央値／P95。

|項目|表示なし|表示あり|
|---|---:|---:|
|CPU描画記録（µs）|33.3 / 88.3|43.9 / 154.3|
|GPU区間（µs）|32.736 / 33.856|37.296 / 39.200|
|Present待ち込みフレーム区間（ms）|16.45 / 17.33|16.45 / 17.17|
|入力組み立て三角形数|20|44|

[Releaseログ](testing/tutorial-phase9/practical.log)／[生データ](testing/tutorial-phase9/practical.csv)／[GBV](testing/tutorial-phase9/practical-gbv.log)。GBVは別の3セット（計60フレーム）で警告・エラー・破棄0。取得SRV数は毎セット10、Scene用Texture解放後は2。新規常駐Textureなし（既存Atlasの差し替え）。プロセスLocal使用量の取得値は通常実行で各セット146,231,296 bytes。フレーム全体や個別Draw Callの実数、大規模農場・他GPUでの負荷はこの計測で保証しない。

**未検証**：人による初見、物理機器での新ショートカットとパッド補助の再通し、最終版で全30日間を通す試験、実ゲーム全経路のGBV、他解像度の新表示。長い初回練習の完了→復帰直後の8/16秒誘導は今回の動画には含めていない（通常地形の操作とUIの段階境界を別々に確認）。品評会の文言はレイアウト／確定条件の回帰までで、今回あらためて受付から提出までを撮り直してはいない。

## 初見試験

[現行版](../tools/tests/start_phase8b_baseline.cmd) と改善版で、同じ隔離農場・入力機器を使う。説明起点やボタン名は教えず、「じょうろなしで畝に水を」「水カビから作物を守って」「種を買って育てて」「次の品評会にこの1個を」。防カビ剤は無病・発病済みの株を分け、所持数・予防状態を本人が説明できるか確認する。購入のみ、選択のみ、病株のクリックは成功ではない。別の畝で再現できるか、操作がない原因がUIか仕様かも記録。初見の方が参加可能との連絡はあるが、人による結果・物理機器試験は未取得。
