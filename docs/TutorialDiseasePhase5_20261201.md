# Phase 5：畑に残る病害と、覚えた操作を分ける

2026-12-01。対象は本編の見下ろし農場。農業ルール、価格、日程、セーブの項目、対応入力機器は変更していない。Phase 6は未着手。

## 何を見て何をするか

|台帳|実際の発生・表示|確認する結果|案内が終わっても残すもの|
|---|---|---|---|
|L19 害虫|有効な農場の警告株。既存の課題を押すと対象に移動し、選択した株を駆除。初回の選び方は短文、以後は残数と被害を表示|同じ警告株に対する `FarmPestSystem::Cure` の成功。フォーカスや説明表示だけでは成功にしない|残った株、後日の再発、既に受けた品質減点。L18の虫よけを買い直させない|
|L20 原因への対処|予兆・発病中の生育株を案内。水路から追加給水でき、かつ過湿なら取水停止。閉鎖済み、雨だけ、受水不能なら「切る」を要求しない|実際の取水変更と、成長ステップで悪化が止まった事象を別記録する。自然改善は本人の操作実績ではない|閉めた直後も過湿ならまだ過湿。再悪化時は現在の病状から案内を選び直す|
|L21 回復|選んだ株に「まだ過湿」「過湿解消・回復待ち」。他の株の作業やメニューをロックしない|同一の成長ステップ内の同じ生育株で、病状がHealthyに戻り、蓄積した過湿ストレスもゼロとなった書き込み成功だけ|初回の回復は対象選択中だけ短く表示。他株の緊急警告があればそちらが先。収穫、植え替え、Undo、薬で病状が消えただけなら不成立|
|L22 予防薬|用品店の商品説明と、畑の既存の使用欄。発病前の対象のみ散布できる|購入ではなく `FarmFungicideSystem::Apply` が実際に成立|保護中の残り秒、発病後の拒否。必須購入や新しい治療手段はない|

選んだ・操作できた・農場で何かが起きた、の三つを区別する。文字が描かれたことを「読んだ」「理解した」とは記録しない。理解度は人の試験で測る。学習経験は今回の農場セッション内のみ。ロードや農場交換では履歴を推定しない。確定した有料拡張だけは経験を引き継ぐ。経験は解放条件ではない。

## 既存仕様と通知の順序

- 害虫の初発候補日は6・16・26日。有効な株が必要で、毎フレームの発生抽選ではない。拡散版では警告から2日以上経った株から上下左右の対象へ、同時最大3株。放置翌日から品質が1日6点、最大18点低下。虫よけは自マスと上下左右1マスを保護。駆除は将来の被害を止めるだけで減点は払い戻さない。旧版の単独発生ルールは変更していない。
- 水カビは対象作物の過湿への曝露で、6シミュレーション秒で予兆、26秒で発病。発病中の成長倍率は0.90。取水を切って水分が下がれば悪化は止まり得るが、過湿のうちは蓄積値を減らさない。過湿を脱して初めて減少し、再過湿で悪化し得る。最大蓄積から回復には過湿解消後6シミュレーション秒。発病前の防カビ剤は1個で1株を20シミュレーション秒保護する。成熟株に回復待ちや追加給水を要求しない。既存の病変描画は別に残る。
- 大会当日・締切の画面は畑の課題より先に構築する。畑では害虫→要対処の水カビが通常の入荷・開拓より先。回復待ちだけならメニューの入荷・開拓案内を止めない。病状を隠して既読にするキューは作らず、表示と入力の直前に現状で判断する。見積失効や先回り購入に古い案内を再生しない。
- 選択中の回復結果は最大4実秒。別の病害・作物変更で取り消すことがある。すべての回復を一覧に残す仕組みではない。現在地の判断を優先した。初回の帰農ガイドと緊急病害が重なる場合は、特定マスへ固定するガイドを解除して通常操作に戻す。

## 実画面

26日目、5×4、通常Release、1280×720、見下ろしカメラ。配布リソースの開拓体験盤を隔離コピーし、実際に読み込み可能なテストセーブで開始。右の株だけが水カビ、害虫は二株。撮影はゲームウィンドウへの自動マウス入力であり、プレイヤーのセーブは利用していない。

|場面|元の解像度のPNG|
|---|---|
|部分駆除|[2株](testing/tutorial-phase5/pests-two.png) → [残り1株](testing/tutorial-phase5/pests-one.png)|
|取水が開いていた別テイク|[発病株の取水を切る](testing/tutorial-phase5/mold-stop.png)|
|初めから閉じていた場合|[まだ過湿](testing/tutorial-phase5/mold-wet.png) → [過湿解消・回復待ち](testing/tutorial-phase5/mold-wait.png) → [この株は回復](testing/tutorial-phase5/mold-recovered.png)|
|今回の視認性修正|[修正前：草に直接重なる白文字](testing/tutorial-phase5/before-contrast.png) → [修正後：既存の課題背景に病名と行動](testing/tutorial-phase5/mold-wet.png)|

## 責務・変更ファイル

|場所|責務と変更|
|---|---|
|`project/application/farm/core/FarmGrid.{h,cpp}`|株・病状・成熟の変化で表示キャッシュを無効化する通し番号。保存しない|
|`farm/system/FarmGrowthSystem.{h,cpp}`, `FarmSimulationStepSystem.h`|本物の成長更新から過湿軽減・実回復の小さな結果を返す。単なる前後フレーム比較では同じ作物の植え替えを識別できないため。固定更新・早送りが同じ経路を使用|
|`farm/system/FarmDiseaseLessons.h`（新規）|現在の対象の集計とセッション経験を別管理。ポインタを保持せず、農場世代・状態の変更番号・選択マスを確認。イベントを蓄積しない|
|`farm/system/FarmRuntimeController.{h,cpp}`, `FarmRuntimeMenu.cpp`|成功後だけ経験を渡す。病害と開拓等の表示を仲裁。表示時の古い対象への入力を拒否|
|`gameplay/GamePlaySession{System,Editor}.cpp`|成長更新へ観察先を同期的に貸し、取水変更が確定した場合だけ結果を渡す。Game・Sceneは変更なし|
|`farm/ui/FarmRuntimeUI.h`, `FarmPestView.h`, `FarmFieldActionView.h`, `FarmTerrainView.h`|既存の課題・使用欄・詳細案内に表示。同じ取水助言を参照し、水路が供給できないときに閉鎖を促さない。UIで病状や回復を計算しない|
|`tools/generate_farm_runtime_labels.py`, `farm/ui/FarmRuntimeLabels.h`, `project/Resources/ui/farm_runtime_menu.png`|既存日本語アトラスを更新。最終1079ラベル・3840×3762。恒久パネル、追加テクスチャ、専用描画Passなし|
|`project/CG2_00_01.vcxproj{,.filters}`, `tools/tests/farm_{bed_meter,development,contest_outcome}_test.cpp`, `tools/tests/farm_meter_gpu.cpp`|ヘッダ登録、回帰、計測。撮影用にはローカルの `generated/tutorial_meter_phase1/capture.ps1` に隔離農場のルートを追加|

`farm/`・`gameplay/` は上表内では `project/application/` 基準。学習のためのルールJSON、GPUオブジェクト、通知購読、毎フレームの農場コピーは追加していない。可変長の通知列もない。全株の新規走査は変更番号または農場世代の変化時だけ。既存の害虫探索・既存の病害演出走査までなくなったわけではない。無効なマスはGetTileで拒否。古い農場や同じ位置の別株へ操作を通さないため、無関係な病状変化でも古いボタンを失効させる保守的な方式。

## 検証

|区分|確認した範囲|
|---|---|
|自動・病害|駆除失敗と実成功、他株の警告、再発、閉鎖とUndo、回復中に再過湿、片方だけ実回復、植え替え、農場交換、薬の拒否・保護と実回復の区別。一時的に予兆未満に戻っても曝露が増える境界を回復から除外|
|自動・競合|新作物の保留・復帰、開拓保留→復帰／保留中の資金減少→失効、連続2回拡張、期限モーダルが病害経験を書き換えないこと。全順列の実画面試験ではない|
|回帰|bed_meter、development、runtime_view、pest、pest_spread、mold（防カビ剤・保存移行含む）、irrigation_intake、contest_outcome。x64 Releaseリンク成功|
|DirectX 12|最終版と同じゲーム経路をDebug Layer＋GPU-Based Validationで2233フレーム。InfoQueueは警告0・エラー0・破棄0。240〜2220フレームの60フレーム間隔標本はSRV 100、TextureManager推定122,452,736 bytesで一定。[ログ](testing/tutorial-phase5/meter-field.log)・[標本](testing/tutorial-phase5/meter-field.csv)|
|CPU実測|MSVC /O2、5×6、1株が発病、選択マスを巡回。10万回ウォームアップ後、選択変更＋キャッシュ済み判定10万回×3回で6.291 / 6.231 / 6.093 ns/回。再構築やフレーム全体の所要時間ではない|
|描画実測|RTX 4060 Laptop GPU、1280×720、GBVなし。対象未選択の害虫課題1行と、同じ課題＋初回の説明1行をABBAで比較。120フレーム×3回、各回先頭20フレーム除外、各条件150標本。中央値はCPU描画12.65→13.30 µs、GPU描画24.976→27.840 µs、三角形4→8、PS invocations 30,414→53,366。表示部分のみ。同期等を含むフレーム中央値16.585→16.614 msからゲーム全体の差は結論しない。[ログ](testing/tutorial-phase5/disease-release.log)・[生CSV](testing/tutorial-phase5/disease-release.csv)|

既存のSpriteとアトラスを同一Passで利用するため、製品側に新しいDescriptor、Resource State、Barrier、Fenceの所有・破棄経路はない。診断用Readbackは既存のDirect QueueのフレームFence完了後に読む。描画単体の3回の生成・解放でSRVは毎回10→2、テクスチャ推定94,136,344 bytes。三角形数をDraw Call数と同一視しない。PIXによるフレーム全体のDraw Call数、状態更新を含むヒープ割当の全数、別GPU、長時間の全農場遷移は未計測。

## 初見テストと移行判断

技術面はPhase 6着手可。初見の理解度は未検証。[既存の記録票](TutorialMeterPlaytest_20261130.md)に、機器・開始条件・最初に注目した表示・ヒント回数・本人の説明・誤操作を記録する。①「この畑を手当てしてください」とだけ伝える。②一株を駆除したあと、別株に気付くかを見る。③「取水を止めたので治りましたか」と誘導せず、「今この畝はどうなっていますか」と聞く。④回復待ちの間に別の仕事に戻れるか、⑤防カビ剤の用途を区別できるかを観察する。不正解でも病害を再発させて課題を強制しない。実パッド・人のマウス・キー操作の通し試験、FPS画面、全競合の手動試験は未実施。

## 参考にした判断

- [Factorio TipsAndTricksItem](https://lua-api.factorio.com/latest/prototypes/TipsAndTricksItem.html)・[開発者解説](https://www.factorio.com/blog/post/fff-361)：発生と説明の省略を分離。本作に大規模な依存グラフや長い通知列は不要。
- [Roblox Onboarding](https://create.roblox.com/docs/production/game-design/onboarding-techniques)・[XAG 109](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/109)：架空の失敗を作らず実際の問題と必要な操作を同じ場面に置いた。
- [XAG 103](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/103)・[XAG 114](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/114)：株の見た目だけに依存せず、病名・対処・結果を既存の場所に表示。ガイドライン全体への適合を主張するものではない。
- [Mechanistry：Timberborn Update 5](https://mechanistry.com/press/timberborn-launches-update-5-badwater)：水を流せることと安全なことを別に読ませるという観点のみ参照。本作に水質や汚染水の新ルールは追加しなかった。
