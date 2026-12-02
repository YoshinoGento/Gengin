# 水分・成長メーター Phase 1.5 検証

**判定：Phase 2の基礎部分に着手可。初見で理解できること、全機器で読めることは未認定。** 水分は内側の連続量、成長は外周の20段階、収穫できるかどうかは別の判定。残り時間ではない。講評・害虫・水カビなど後続の学習項目は今回実装していない。

## 何が変わったか

- 通常カメラの練習画面で、旧版は星が目盛りとトマトの明部に紛れた。外周を41から49論理pxに広げ、暗い連続輪郭、切れ目、太い星の縁を追加。内周31px、過湿の「!」は中央のまま大きくした。配置・衝突判定も同じ余白定数を使う。メーターが増えるのではなく、注目中の一つが変わる。
- 注目したときに既存の「じょうろ」「水路」「チェック」が一律の芽に置き換わっていた。同じ畝にある案内を残し、ない場合は作物の水分区分を参照。乾きの水滴は「直ちに水やりせよ」という命令ではない。水路給水中は既存の課題文と組み合わせる。完熟かつ収納不可なら通常は箱、星なし。過湿なら中央の「!」を優先し、満杯の理由は既存の選択時の課題欄「収穫物の保管庫が満杯」で確認する。空の土に作物別適量を仮定しない。
- 旧式の単精度乗算で85%の直前の1 floatが17目盛りになった。ゲームが保持するfloatで表現可能な各境界と突き合わせるよう修正した。100%直前で20になる不具合は旧版でも再現せず、今回も19。成熟や農具の可否をこの丸めから判定しない。

## 画面・成果の境界

同じ通常カメラ・同じ操作列・1280×720。元セーブは使用せず別の作業フォルダで起動。下の画像はシーンを再現して描いた図ではなく、ゲームウィンドウを取得したもの。

| 場面 | 証拠・判定 |
|---|---|
| 完熟トマト | [旧版の実画面](../generated/tutorial_meter_phase1/final-release/frames/05-practice-ripe-tomato-before-pick.png)・[新版の実画面](../generated/tutorial_meter_phase1/phase15-final/frames/05-practice-ripe-tomato-before-pick.png)・[同領域を2倍で比較、左が旧](../generated/tutorial_meter_phase1/phase15-final/ripe-before-after.png)。中央のかご、外周の明るい目盛りを確認。星だけに頼る設計にはしない。 |
| 未成熟と収穫後 | [播種直後](../generated/tutorial_meter_phase1/phase15-final/frames/04-practice-fresh-carrot.png)・[収穫直後](../generated/tutorial_meter_phase1/phase15-final/frames/06-practice-after-pick.png)。空の成長目盛りと、外周のない土を区別できる。 |
| 本編・水路に隣接する畝 | [本編の播種後](../generated/tutorial_meter_phase1/phase15-final/frames/09-main-after-sowing.png)。上部課題とホイール案内に重ならず、草・土・水際の近くで内外を確認。水面そのものを選択した場合は土メーターを出さない仕様。 |
| 過湿＋収穫可 | 自動テストで両条件成立、GPU検証盤で同一フレームに過湿文字盤と収穫外周を送信。人が通常距離で同時に識別できるかは未検証。 |
| 満杯・病害・入力 | 満杯は実際のコマンド拒否と既存課題の選択を自動確認。満杯、害虫と水カビの同時表示、キーボード単独・物理パッドの今回の実画面判定は未実施。入力元にかかわらず、畝を特定した後は同一の読み取り・描画処理。 |

## コード・回帰

| 変更・確認箇所 | 責務と確認内容 |
|---|---|
| `project/application/farm/system/FarmBedMeter.h` | グリッドの有効な土・作物を読み、既存Growthの水分区分、収穫コマンドの評価、Economyの格納可否を値で返す。null、マス範囲、占有物、非有限値・範囲外を描画前に拒否。作物ポインタの持ち越しなし。 |
| `project/application/farm/system/FarmRuntimeForecast.cpp` | マウスは実際に指した畝、キーは選択畝。同じ読取結果から既存の最大3枠に配置。既存案内を再利用し、描画のための状態変更なし。 |
| `project/application/farm/ui/FarmRuntimeUI.h`、`tools/generate_farm_runtime_labels.py`、生成した `project/Resources/ui/farm_runtime_menu.png` と `project/application/farm/ui/FarmRuntimeLabels.h` | 共通余白と既存Atlas内の絵柄、画像と対応する識別値を更新。独立のTexture・PSO・Descriptor・Panelは追加していない。固定の目盛り・余白は定数、作物閾値は既存のルール表。UIに乾湿・収穫の閾値を持たせない。 |
| `tools/tests/farm_bed_meter_test.cpp` | 4作物の各5%境界の直前・境界・直後、播種、給水、過湿、実際の減速から回復まで、収穫可・格納不可、無効マス・消失、練習と本編の読み取りを検証。 |
| `tools/tests/farm_meter_gpu.cpp`、`farm_meter_gpu.targets` | 別名の検証用エントリ。製品のGame・Scene・セーブ・入力対応は変更していない。検証盤でも実際の農具で収穫・Undoし、既存のSpriteとUIを描画。 |

Release x64ビルド成功。CPUテストは `run_farm_bed_meter_test.cmd`、`run_farm_water_guidance_test.cmd`（800条件とガード）、`run_farm_mold_test.cmd` が成功。セーブ形式の変更なし。データ読取・メーター配置・描画には新しい毎フレームのコンテナ確保や文字列構築はない。プロセス全体のヒープ確保回数は**未計測**。マウスのマス探索や、全農場を描いた場合のCPU/GPU差を以下のHUD測定から推定しない。

追加回帰：`run_farm_runtime_view_test.cmd` 成功。Atlasの整合、320通りのメニュー配置、キーによる移動ロジック、課題・ホットバーの当たり領域、重なり判定、カメラ162姿勢を含む。これはキーボード実機の通しプレイとは別。

## DirectX 12 と性能

NVIDIA GeForce RTX 4060 Laptop GPU、1280×720。別プロセスで①通常Release、②ReleaseのゲームコードにDevice生成前からDebug Layer＋GPU-Based Validation、③同じSprite描画の検証盤を実行。

- **実ゲーム**：タイトル→練習（対象変更・耕作・播種・水やり・収穫）→自分の畑・播種→正常終了。実画面と[診断ログ](../generated/tutorial_meter_phase1/phase15-field-gbv/run/meter-field.log)の両方を照合。1,691フレーム、警告0、エラー0、破棄メッセージ0。[実ゲームの資源数の推移](../generated/tutorial_meter_phase1/phase15-field-gbv/run/meter-field.csv)は60フレームごとの標本であり、瞬間最大値ではない。
- **検証盤**：本物のRuntimeUIを3回生成・描画・破棄。各20フレーム、マス選択→過湿完熟→収穫→Undoを反復。GPUのPipeline Statisticsで実描画を確認。各回SRVは使用中10→Scene Texture解放後2。GBVの警告・エラー・破棄0。[検証ログ](../generated/tutorial_meter_phase1/phase15-final/run/meter-gbv.log)。これはSceneManagerのタイトル往復3回を意味しない。
- 共有Atlasは既存SRVのままShaderから読む。各Spriteは別々の既存Upload領域を利用。現行のDirect QueueはPostDrawでPRESENTへのBarrier、submit、Signal、Fence完了待ちの後にAllocatorとCommand ListをReset。検証QueryのResolve先はCOPY_DESTのReadbackで、同じFence後だけMap・再利用する。従ってこの経路に追加Barrierは不要。将来複数フレームを並列にする場合、この再利用条件のままにはできない。

**Release、GPU診断無効**。同じ完熟畝のHUDを同じ位置に固定し、背景なしでoff/on/on/off順。各回120フレームの先頭24を除外し3回、各条件144標本。CPUはRuntimeUI::Draw、GPUは同区間のTimestamp差、FrameはPresentとFence待ちを含みCSV書き込みを除く。以下は中央値、括弧内はp95。[全標本](../generated/tutorial_meter_phase1/phase15-final/run/meter-release.csv)・[資源ログ](../generated/tutorial_meter_phase1/phase15-final/run/meter-release.log)。

| 測定 | なし | あり |
|---|---:|---:|
| CPU描画 µs | 4.50 (5.50) | 44.05 (64.30) |
| GPU描画 µs | 0.352 (0.352) | 6.688 (7.264) |
| Frame ms | 16.479 (16.962) | 16.498 (17.102) |
| 三角形 / Pixel Shader invocations | 0 / 0 | 6 / 3,803 |
| Sprite Draw Call | 0 | 3（外周・内周・中央、2三角形/呼出しをソースと統計で照合） |
| 割り当て済みSRV | 10 | 10 |

3回の各サイクル末で既存Textureの推定合計90,910,744 B、DXGIのローカルメモリ使用142,299,136 B（Release）。これはプロセスと既存描画資源を含み、メーター1個の占有量ではない。Present待ちを含むFrame中央値の差はGPUの処理時間ではない。PIX Capture、フル農場A/B、他GPU・DPI、長時間リーク、実入力の評価は未実施。

## 再実行と次の判断

1. 製品のRelease x64を通常ビルドし、上記3つのCPUテストを実行。製品撮影には `generated/tutorial_meter_phase1/prepare.ps1` で新しいTakeを作り、ビルドとSHA256を指定して固定してから同フォルダの `capture.ps1` を使用。撮影中は他のアプリを操作しない。
2. 検証用は同じReleaseビルドに `/p:ForceImportAfterCppTargets=<絶対パス>\tools\tests\farm_meter_gpu.targets` を付けて別名の `FarmMeterGpuCheck.exe` を作る。製品の代わりに配布しない。作業ディレクトリはゲームのシェーダー・DLL・UIを含む **generated配下の隔離run** とする。引数 `gbv` と `release` を別々に実行。各モードのログ・CSVはそのrunへ出るため再測定前に保管する。GPU診断にはWindowsのGraphics Toolsが必要。
3. 初見テストは[記録票](TutorialMeterPlaytest_20261130.md)参照。星の形そのものが認識できるかより、**まだ育てる／収穫する／保管庫を空ける**を畑で正しく選べるかを優先する。初見で混同が続く場合は新規パネルを増やす前に既存課題文と星の形・配置を再検討。学習台帳の全面実装は保留。

参考：[XAG 102](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/102)を輪郭と背景差、[XAG 103](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/103)を形と位置の併用、[XAG 109](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/109)を現在の目的と次の操作を同じ課題欄に残す判断に使用。XAGの適合認定ではない。[Microsoft GBV](https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-d3d12-debug-layer-gpu-based-validation)・[D3D12 Timing](https://learn.microsoft.com/en-us/windows/win32/direct3d12/timing)・[PIX Timing Captures](https://learn.microsoft.com/en-us/windows/pix/timing-captures/timing-captures-overview)を基に、正当性の検証と通常Releaseの計測を分離した。
