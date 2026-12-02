# 29項目の提出前監査

設計台帳の理想文ではなく、既存画面の表示例を記した。「終」は今回確認するソフトの事象で、人が意味を理解したという判定ではない。全29項目の永続習得フラグはない。実＝対象の学習経路あり、部＝設計の一部のみ、代＝本体の画面で代替。不要な反復課題は意図的に省略し、未実装の学習判定を成功扱いしない。

優先：期限＝停止中の受付、警＝現に対処が必要、作＝作業中、任＝自発的参照、低＝待機。固定順位ではなく、表示中の画面・選択株・期限・取引成立が優先される。ファイル名は `project/application/farm/system` または `ui` 内の同名ファイル。試験名は `tools/tests/run_farm_*_test.cmd` の *。CPU試験は関連するルールの証拠であり、文言理解や全画面実行の証拠ではない。今回の結果は[最終報告](TutorialFinalPhase7_20261201.md)。

|ID・実装|主なファイル／判定元|発生 → 終／省略|優先・実表示例|再確認|試験・残課題|
|---|---|---|---|---|---|
|01 実 目的と入力|FarmCanalLessonView.h / FarmContestSeasonSystem.h|開始前 → 入口を離れる／再練習任意|任「畑仕事：マウスかキーボード／練習はパッドも可」|練習入口・大会目標|開始画面・実パッド未試験|
|02 実 農具と対象|FarmRuntimeHotbar.cpp / FarmCanalLessonSystem.cpp|照準・道具選択 → 対象で実行／先行成功は反復不要|作「ホイールで道具切替　畑を左クリックで作業」|操作案内|field_controls・物理ホイール未試験|
|03 実 耕作|FarmCanalLessonSystem.cpp / FarmToolActionSystem.cpp|未耕作 → 実際に耕す／耕作済みなら次へ|作「次：畑を耕す」|クワと畑の課題|play_loop、本編自選畝|
|04 実 購入|FarmRuntimeMenu.cpp / FarmSeedShopSystem|種不足 → 購入確定で在庫増／所持種あり|作「次：種を買う」|種屋の商品・見積|seed_shop、実画面・全機器取消は別|
|05 実 播種|FarmToolActionSystem.cpp / FarmRuntimeHotbar.cpp|種と空き畝 → 実播種／先に植えた株をやり直さない|作「種袋で、耕した畝にニンジンをまこう。」|種袋と畝|本編の自選畝。二畝目の強制は意図的省略|
|06 実 水分|FarmBedMeter.h|未植付の土を選択 → 内周を表示／畑外は消える|作「給水中」、しずく|別の土に照準|bed_meter・理解は未検証|
|07 実 手給水|FarmGrowthSystem / FarmWaterGuidanceView.h|選択畝が不足 → 水やり成立／水路で足りる時は要求しない|作「乾いた畝：じょうろで水やり」|畝・水分計|play_loop、画面|
|08 実 仮置き|FarmCanalLessonSystem.cpp / FarmIrrigationPreviewSystem|編集候補 → 確定・取消／閉じたら予測失効|作「予測：この道なら届く。まだ畝には流していません。」|練習・地形|irrigation_intake。取消は受水ではない|
|09 実 灌漑|FarmCanalLessonSystem.cpp / FarmSimulationStepSystem.h|接続 → 実給水を受けた対象／先行受水なら再施工不要|作「畝に水が届いた！ じょうろの代わりに水路が給水。」|別の株にも挑戦|irrigation_intake・別経路の練習画面|
|10 実 高さ|FarmIrrigationPreviewSystem / FarmCanalLessonView.h|候補・段差 → 予測を比較・施工／掘り直し任意|作「水源からつながる？ 水は高い方へ登れません。」|地形・講評|irrigation_balance・設計判断は未試験|
|11 実 取水|FarmHomeIntake.h / FarmCanalLessonSystem.cpp|給水対象 → 開閉後の実受水を区別／適量なら強制しない|作「次：自動給水を切る」|対象畝・取水欄|intake_restart、練習の停止と再開|
|12 実 成長|FarmBedMeter.h / FarmCanalLessonView.h|植付 → 外周と成熟表示／収穫で土のみ|作「星のある株はどれ？ かごを選んで収穫しよう。」|焦点畝|bed_meter、練習と本編。満杯の判断は人で未確認|
|13 部 品質・重さ|FarmCropQualitySystem / FarmContestDetailView.h|実個体・講評 → 値を参照／同品種の記録なしなら前回差なし|任「大きさを見比べる」|品質・サイズの頁|contest_presentation。世話の習得履歴なし|
|14 実 収穫|FarmToolActionSystem.cpp / FarmHarvestDisplaySystem.h|熟株・空きあり → 個体格納／消失・満杯は成功でない|作「収穫物は保管庫へ。売ったお金で次の種を。」|かご・展示台|play_loop、本編収穫→個体表示|
|15 部 経営|FarmHarvestDisplaySystem.h / FarmEconomySystem.cpp|実個体あり → 保護または売却確定／保護品や取消では売上なし|任「保護する」|展示台・保管庫|trade・本編保護。経営全体の習得記録なし|
|16 実 入荷|FarmProgressLessons.h / FarmSeedShopSystem|許可品種増 → 入荷表示・初使用／旧農場で新解放と決めない|任「種屋にトマトが入荷。育てる野菜を選べます」|種屋・段階表|stage_progression・全品種の種まき再試験はしない|
|17 実 拡張|FarmProgressLessons.h / FarmDevelopmentSystem|売上ランク・有効見積 → 拡張／見積失効で撤回・次列可なら再案内|任「畑を一列広げられます。「土地拡張」で費用を確認」|開拓見積|development、連続拡張は履歴と現状を分離|
|18 実 設備|FarmProgressLessons.h / FarmRepellentSystem|利用可能な設備 → 有効位置に配置／警告株の駆除は別|任「虫よけ：守りたい株の隣の空き地を選ぼう」|設備の保護範囲|repellent。理解は未試験|
|19 実 害虫|FarmDiseaseLessons.h / FarmPestSystem|警告株 → 対象で駆除成功／先回りなら長文不要|警「印の株を選び、網で駆除」|畑の残数・印|pest、pest_spread。残株は警告継続|
|20 実 過湿原因|FarmDiseaseLessons.h / FarmMoldSystem|病状と給水 → 対象の取水停止／閉じていれば再操作なし|警「水カビ発病：乾き待ち」|選択株・取水欄|mold・停止だけでは完治しない|
|21 実 回復|FarmDiseaseLessons.h / FarmMoldSystem|過湿解消 → 同株の実回復／収穫・植替えは失効|低「水カビ：過湿解消・回復待ち」|対象株|mold。自然回復は本人の治療実績ではない|
|22 実 予防|FarmDiseaseLessons.h / FarmToolActionSystem.cpp|対象・予防薬あり → 散布確定／発病株に治療を促さない|任「防カビ剤」|種屋・道具の可否|mold。購入だけでは使用成功でない|
|23 代 天候と時間|FarmWeatherView.h / FarmTimeAdvanceSystem.h|日変化・停止 → 理由を表示／解除時に失効|作「明日は雨：畑の水分と取水を確認」|詳細表示・日程|weather、time_advance。独立習得判定なし|
|24 実 出品|FarmContestSeasonSystem.h / FarmQualityView.h|日程・適格個体 → 当日の提出確定／予約だけは未提出・翌日失効|期限「当日を過ぎると提出できません。自動提出はしません」|目標・受付|contest_outcome、本編で手動提出|
|25 実 講評|FarmContestDetailView.h|確定結果 → 講評を読める／前回記録がない場合は今回分のみ|任「講評」「品質」「大きさ」|大会結果を開き直す|contest_presentation。改善の因果は保証しない|
|26 実 結末|FarmContestOutcomeSystem / FarmContestOutcomeView.h|最終提出または期日終了 → 実結果／フリーに期限なし|期限「未出品のため、採点はありません」|終幕・提出済み結果|contest_outcome。勝利を学習条件にしない|
|27 代 再開支援|FarmRecoverySystem|種・作物・購入資金なし等 → 支援の確定／不要なら出さない|作「支援内容：ニンジンの種１個」|再開支援|recovery。受給を全員に強制しない|
|28 部 保存・比較|FarmDocumentSystem.cpp / FarmGrowthComparisonSystem|本人が保存／比較を開く → 実処理／使わない機能は任意|低「まず：２つの畑をＡ・Ｂに登録し開始」|記録・生育比較|record_book、experience。二機能の習得履歴なし|
|29 代 操作・設定|FarmControlGuideView.h / FarmRuntimeMenu.cpp|本人が開く → 戻る／機器変更を強要しない|低「操作」「畑に降りる」|畑の操作欄・設定|input_visibility。実機別全経路は未試験|

「実」は学習済みを保存するという意味ではない。説明の既読を条件に機能をロックする全体台帳、初見の理解の自動判定、全員への二度目の病害や播種の強制は追加していない。
