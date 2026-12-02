# 水路農業：畝の読み取りメーター（Phase 1）

同じ畝の「土がどれだけ湿っているか」「株がどこまで育ったか」「今かごに入れられるか」を別々に読む。通常の見下ろし画面、練習、練習から帰った直後の案内で使う。新規ウィンドウ、農業ルール、入力バインド、セーブ項目、学習既読フラグは追加していない。

## 畑での見方

| 指した／選んだ対象 | 内周 | 外周・中央 |
|---|---|---|
| 土（未耕作、耕作済み、収穫直後） | 実水分。ゼロでも空の輪と水滴を残す | 成長の輪なし。水が多くても、植えていない作物の過湿警告は出さない |
| 生育中の株 | 実水分。作物の適正上限を超えると赤と「！」 | 20節で実成長を表示。時間予測ではない。芽と、まだ埋まっていない節を見比べる |
| 完熟株 | 成熟しても水分は読める | 成長は満杯。収穫・格納ができる場合だけ星とかご。過湿と同時なら中央は「！」のまま外周に星 |
| 水路、水源、忌避草、畑外、HUDに乗せたマウス | 読み取り対象外 | 直前に指した畝の焦点メーターは残さない。非焦点の既存の作業マークは別 |

マウスはクリック不要。キーでマスを移動したときは選択畝、すでに対応している練習のパッド操作でも選択畝。作業指示の黄色い角枠と、観察している畝は一致しなくてもよい。道具・種のホイール表示は、可能な別の角に移し、メーター自体は入力を消費しない。店・地形編集・観察・FPS等の専用画面に、新たなメーターは持ち込まない。

練習では、耕すときに内周、まくときに外周、水やりで「！」、収穫で星を紹介する。既存の4つの課題文だけを変更。ニンジンの成長を加速せず、別の完熟トマトと比較できる。輪を見ることを課題達成や本編解放の条件にはしない。

## 実装と判断

1. 入力の種類と現在の画面から、Controllerが**表示盤面**と対象マスを解決する。練習は実際の練習盤を読む。ホバーで選択を変えず、予測盤の水分や別の農場の在庫を参照しない。
2. `farm::ReadBedMeter` は `FarmGrid::GetTile` で範囲を検査し、有限な0～1の水分・成長だけを読む。作物別の過湿は `FarmGrowthSystem::Evaluate`、成熟は `IsHarvestReady`、収穫・格納は `EvaluateTool` と `CanAddHarvest` を利用。水カビによる成長倍率は引き続き成長Systemの責務で、表示側は掛け直さない。
3. 通常の作物プロフィールの既定適正帯はニンジン35～80%、トマト45～65%、かぼちゃ50～80%（`FarmRules`）。これを表示条件として転記せず、その盤面に適用する成長Systemの判定を使う。
4. **設計書からの明確化：成長100%と収穫可能は同義ではない。** 保管庫満杯・記録ID枯渇等で格納できない株でも外周は20/20。19/20に戻すと、プレイヤーが「もう少し待てば収穫できる」と誤認する。収穫の星だけを消す。実格納の検査を読み取り用にも共用し、毎フレームの在庫コピーや仮収穫は行わない。
5. フレーム内の値だけを `View::BedMark` に渡す。既存最大3畝の枠内で同一畝を合成し、焦点にだけ成長外周を描く。適地の種袋／鍬の印は維持。カメラなし・不正マスを描かず、HUDに重なる場合は反対の角、両方使えなければ表示を抑える。

| 変更ファイル（ディレクトリはリポジトリ基準） | 責務 |
|---|---|
| `project/application/farm/system/FarmBedMeter.h` | 1畝の実状態を値として返す。ゲーム状態は変更しない |
| 同 `FarmEconomySystem.h/.cpp` | 記録付き収穫の既存格納条件を副作用のない問い合わせと書き込みで共用 |
| 同 `FarmCanalLessonSystem.h/.cpp` | 練習盤の農具／経済をconstで貸し、練習日を操作と照会で共用 |
| 同 `FarmRuntimeController.h/.cpp`、`FarmRuntimeForecast.cpp` | 表示時の入力機器、盤面、焦点を決め、既存畝印と合成 |
| `project/application/farm/ui/FarmRuntimeUI.h/.cpp`、`FarmHotbarView.h` | 値の描画、Sprite上限、ホイール表示との重なり回避 |
| `tools/generate_farm_runtime_labels.py`、`project/application/farm/ui/FarmRuntimeLabels.h`、`project/Resources/ui/farm_runtime_menu.png` | 課題文・外周と星を既存atlasの生成系に収録 |
| `project/CG2_00_01.vcxproj`、`project/CG2_00_01.vcxproj.filters` | 新しいヘッダをIDEに登録 |
| `tools/tests/farm_bed_meter_test.cpp`、`run_farm_bed_meter_test.cmd`、`farm_runtime_view_test.cpp` | 農業ルールとの一致・境界・ホイール表示非干渉の回帰 |

## 実機と自動試験

- x64 Release。通常カメラ、1280×720、独立した作業ディレクトリ、既存セーブの持ち込みなし。自動マウスで練習に入り、耕す、まく、水やり、トマトを収穫、本編復帰を行った。これは実際に描かれた画面の試験であり、物理デバイスを使った人による試験ではない。
- [練習で耕した直後](../generated/tutorial_meter_phase1/final-release/frames/03-practice-empty-after-till.png)、[播種直後のニンジン](../generated/tutorial_meter_phase1/final-release/frames/04-practice-fresh-carrot.png)、[完熟トマト](../generated/tutorial_meter_phase1/final-release/frames/05-practice-ripe-tomato-before-pick.png)、[収穫直後](../generated/tutorial_meter_phase1/final-release/frames/06-practice-after-pick.png)、[本編の未耕作の土](../generated/tutorial_meter_phase1/final-release/frames/07-main-guided-soil.png)、[本編で種を買ってまいた直後](../generated/tutorial_meter_phase1/final-release/frames/09-main-after-sowing.png)。すべて最終Release、[起動バイナリとSHA256](../generated/tutorial_meter_phase1/final-release/build.json)、[実際の入力記録](../generated/tutorial_meter_phase1/final-release/route.log)。保管庫満杯はCPU試験であり、この撮影には含まれない。
- 専用CPU試験：未耕作、耕作済み、播種直後、水分のみの変化、4作物の過湿境界、0～20段と成熟直前、病害による実成長の差、実収穫・Undo・対象消失、非有限値、格納不能の確認。既存回帰：`farm_runtime_view_test`、`farm_irrigation_intake_test`、`farm_mold_test`、`farm_trade_test`。配布版での人間の理解・物理パッドの通し操作を意味しない。
- 最終専用試験は練習の正規コマンドで水路を開いてから収穫まで進め、ニンジン0節／別株トマト20節／収穫後は外周なしを確認。HUD試験では「害虫警告」と「水カビ発病中」を同時に表示し、畝印を出しても害虫の選択先と発病株に予防薬を使えない状態が維持された。警告が重なる場面での人による目視検査とは別。
- 次に初見プレイヤーに聞くのは「どちらが今採れるか」と「赤い！の畝に水を足すか」。答えだけでなく、何を見て判断したかを記録する。小さな星が読み取れない場合は、UIを増やす前に星の大きさ・背景との明暗差を調整する。

## 描画・安全性の境界

MSBuildでRelease x64・Debug x64とも成功。隔離Debug実行の[CDBログ](../generated/tutorial_meter_phase1/debug-route/game-cdb.log)には、実ゲームのDeviceでDebug LayerがGPU-Based Validationを有効にした初期化メッセージ #1016 がある。タイトル／エディタの確認と、実際にメーターを描いたフレームの検証は別。前景を失った状態で他のアプリに入力を送らないため操作を中止した。**メーター描画時のDebug Layer無エラーは未判定**。配布前にはデバッグ用ウィンドウを前景にしたまま、練習の播種・収穫、本編への復帰、シーン再入場を再検査する。

実水分は0～100%の既存101段、外周は空トラックを含む20節。内周の実線と外周の切れ目、過湿の記号を区別し、色だけで判断させない。参考：[Microsoft XAG 103](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/103)、[W3C Use of Color](https://www.w3.org/WAI/WCAG22/Understanding/use-of-color.html)。[XAG 109](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/109) を参考に、説明を今の作業と同じ課題欄に対応させた。ガイドライン適合認定や音声読み上げ対応を意味しない。

- 25pxの畝印に対し内周31px、外周41px（1280×720の仮想画面）。外周は焦点の1株だけ、既存の水分円に比べて1 Quad。裸地で元々印のなかった場所は水分円とアイコンが増える。Spriteは1 Quadにつき1回の `DrawIndexedInstanced`。全面の描画時間短縮や1フレーム全体で常に＋1回とは主張しない。
- 既存の単一atlas（3840×3552）に空き領域を使う。新規のTexture・SRV・PSO・RenderPass・毎フレームのMesh生成はない。固定Spriteプールを広げた分のUpload Resourceはシーン初期化時に確保する。描画中はプールで別Spriteを使い、テクスチャの読取りStateは変えない。既存 `DirectXCommon::PostDraw` は描画QueueのFence完了後にAllocatorをResetする。将来フレームを並列化するなら、Spriteのmapped領域の再利用も改めて審査する。
- 固定長のビューと値返し。対象のポインタをフレーム間で保持しない。毎フレームの新規Resource、Descriptor書換え、農場コピーなし。マウスの床ヒットは既存 `TryPickTile` による盤面走査で、これはO(畝数)。フレーム当たりのCPU/GPU時間、実VRAM、別GPU・DPI、色覚を含む初見の判読率は未測定。大規模盤面で負荷が出た場合に、同フレーム内の既存pickとの共用を先に比較する。
