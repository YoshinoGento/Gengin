# 水路農業で確かめる SR1 設計課題

新機能を作るときは、先に「変更したいものは、状態ごとの振る舞いか、種類ごとの値か、同じ手順か」を決める。三つを混同すると、値を変えるだけで派生クラスや別シーンが必要になる。

## 01_03 State Pattern

[エンジン層：MouseButtonEdges](../project/engine/io/MouseButtonEdges.h) はボタンごとに現在状態を持ち、[Input::UpdateMouseState](../project/engine/io/Input.cpp) が取り出した入力を `State::Sample` に委譲する。`Up` から押せば押下を通知して `Down` へ、`Down` から離せば解放を通知して `Up` へ移る。一方、フォーカス復帰時にすでに押されていたボタンは `WaitForRelease` に入り、最初の解放を**通知せず**に `Up` に戻る。どの通知を出し、次はどの状態になるかを具象状態が決める。不変の状態実体は全ボタンで共有し、フレーム内の押下・解放はボタン別に記録する。

[FarmPlayFlow.cpp](../project/application/farm/system/FarmPlayFlow.cpp) が提出時に示しやすい。①状態を表す5つのクラスがあり、②共通の `Next(Event)` を override し、③本体の `Dispatch` が現在の状態を通じて呼び、④各状態が次の状態を返す。たとえば `Continue` は Briefing なら Playing、Result なら Review、Starting なら自身のまま。状態は不変で、遷移のたびにヒープ確保しない。

**次に状態を足すとき：** まず「現在状態 × 入力 → 次の状態」を表にする。[farm_play_loop_test.cpp](../tools/tests/farm_play_loop_test.cpp) に、進む入力だけでなく無視する入力、シミュレーションを止めるかも足す。作物名や価格は振る舞いではないためStateにしない。状態への委譲と、単なるenumの分類は別物。[著者による State の解説](https://github.com/munificent/game-programming-patterns/blob/master/book/state.markdown)

## 02_01 データドリブン

[FarmQualityView.h](../project/application/farm/ui/FarmQualityView.h) の `LabelsForCrop` は、通常の作物名と取り置き名を同じ行から引く。ニンジンの表示を調べるなら二つのswitchを巡回せず、その行を読む。保存済みIDと行の対応は既存の `ToCropSlot` を使い、旧カブも残す。`None` と不正IDは空表示に落とす。配列を作ったことではなく、**呼び出し元に作物別の分岐が不要**なのが成果。

**次に行を足すとき：** 既存IDを並べ替えず、行数チェックと全作物・不正IDのテストを更新する。道具を使えるかどうかの判定はデータ取得とは役割が違う。UIの表に移さず、担当SystemのPreviewと確定の両方から使う。

## 02_02 調整データの外部ファイル化

- 背景配置：[farm_scene.json](../project/Resources/levels/farm_scene.json) の `objects[].transform` → `LevelLoader::Load` → `GamePlaySessionSystem::LoadSceneLevel` → カメラ・オブジェクト生成。JSONが存在するだけではなく、利用先まで追う。
- 一人称版の開始在庫：[first_person_starting_seeds.json](../project/Resources/farm/first_person_starting_seeds.json) → [FarmStartingSeeds::Load / Apply](../project/application/farm/data/FarmStartingSeeds.h) → `FarmEconomySystem::Initialize`。制作者が編集するのは作物名付きの3項目。既存セーブを書き換える機能ではない。

**試し方：** [farm_experience_test.cpp](../tools/tests/farm_experience_test.cpp) の `CheckStartingSeeds` は、一時ファイルにニンジン2・トマト0・かぼちゃ11を書き、本番のローダーと経済Systemで所持数を確認する。1項目だけが負数・小数・文字列・整数範囲外でも全体を拒否し、直前の有効値を保持する。起動時に有効値がない旧配布版では従来値9・6・6を使いログに残す。調整項目を足すときは、単位・有効範囲・ファイル欠落・失敗時に何を残すかまで決める。

## 02_03 関数化

[FarmRuntimeUI.cpp](../project/application/farm/ui/FarmRuntimeUI.cpp) の `WithOpacity` は、RGBを保ち、元のalphaにUIの不透明度を掛ける。パネル、アトラス文字、数値文字列、アイコン、レーダーがこれを使う。数値文字列では文字ごとのループに入る前に一度だけ計算する。Spriteの選択・描画順・描画数は各呼び出し元のまま。

**見分け方：** 「仕様が変わったら、この2か所は必ず一緒に直すか？」が目安。処理順、失敗時の結果、値を書き戻す先が違うなら、見た目が似ているだけで共通化しない。

## 02_04 引数

x64で `Vector2` は8バイト、RGBAの `std::array<uint8_t, 4>` は4バイト。[Matrix](../project/engine/math/Matrix.h) の2次元演算、[Sprite](../project/engine/2d/Sprite.h) の位置・サイズ設定、[PostEffectManager](../project/engine/effect/PostEffectManager.h) の色入力は値で渡す。入力座標と、計算結果を書き戻す `Vector2&` は区別する。対して[花びらの頂点生成](../project/application/farm/render/FarmCelebrationGeometry.h)、[収穫姿勢](../project/application/farm/render/FarmHarvestPose.h)、[到着時のカメラ](../project/application/farm/system/FarmArrivalPresentation.h)、[池岸の当たり判定](../project/application/farm/system/FarmPondBank.h)、[水滴の頂点生成](../project/application/farm/lab/WaterTrialFlowView.h)では、読み取りだけの `Vector3`・`Vector4`・カメラ姿勢を `const&` で受ける。

課題の基準はx64で8バイトを超える入力値の点検。たとえば `FarmSimulationStepSystem::Step(const Context&)` は、毎ステップ10個の参照・ポインターを含む束をコピーしない。束をconstにしても、その参照先である畑や時計は担当Systemが更新できる。描画色やカメラ位置も、呼び出し中に読むだけなら `const Vector4&` / `const Vector3&`。小さい数値・enumは値でよい。

**変更前に確認：** 読み取りだけなら `const T&`、呼び出し元へ書き戻すなら `T&`、所有して保持するなら値やムーブ。たとえば `GameObject::SetName` は文字列をムーブして保持する。`FarmWalkSystem::Enter` は自身のリセット前の姿勢を保持し、カメラの追従範囲や雨の方向は関数内で加工する。機械的な参照化はしない。コルーチンや次フレームに残る処理では借用先の寿命を別に確認する。8バイトは授業の判定基準であり、参照化による高速化の実測ではない。[C++ Core Guidelines F.16〜F.18](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#Rf-in)

## 02_05 new / delete と所有権

[Game.cpp](../project/application/Game.cpp) が `make_unique<SceneManager>` で所有し、管理者はFactoryを参照で借りる。現在・予約中のSceneは管理者の `unique_ptr` が所有。交換は `std::move`、終了はSceneの解放 → Factory → 描画基盤。`get()` は借用で、所有者の `reset()` 後まで保存しない。HUDの文字Sprite配列は `make_unique<Sprite[]>`。確保失敗は初期化失敗として返す。[C++規格草案 unique_ptr](https://eel.is/c++draft/unique.ptr.single)

GPUメモリをCPUヒープと混同しない。SpriteとObject3dの `construct_at` はMap済み領域でC++オブジェクトの寿命を開始するだけで、VRAMの確保や同期ではない。ResourceはComPtr所有、Map先は借用。永続Mapは可能だが、解放後のポインター使用やGPU使用中の領域の上書きは不可。今回Barrier・Fence・Descriptorの管理方式は変更していない。[construct_at の規定](https://eel.is/c++draft/specialized.construct)、[Microsoft: ID3D12Resource::Map](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12resource-map)

## 次の変更で使うコマンド

Windows、Python 3.11 x64、既存のVisual Studio 18 Community / MSVC x64用。リポジトリのルートでPowerShellから実行する。初回だけ隔離環境を作る。

```powershell
py -3.11 -m venv generated/codex_checks/sr1_venv
& .\generated\codex_checks\sr1_venv\Scripts\python.exe -m pip install -r tools/tests/sr1_requirements.txt
```

```powershell
$env:SR1_PYTHON = (Resolve-Path .\generated\codex_checks\sr1_venv\Scripts\python.exe).Path
.\tools\tests\run_sr1_checks.cmd
# 候補の位置、未解決の構文、列挙できた値渡し型を個別に確認
& $env:SR1_PYTHON tools/tests/sr1_source_check.py --parameters --inventory
```

一括点検は本編の構文検査とC++回帰試験を行い、失敗時は非ゼロ終了する。自作の `project/application`・`project/engine` が対象。ヘッダー、ラムダ、配列newも検索し、コメントと `= delete` を式とは数えない。`--strict` は登録された型の未レビューの値渡しを検出する。任意の型の `sizeof`、マクロ展開、テンプレート実体化、所有権、設計の良し悪しは証明しない。`--inventory` の未登録型と構文エラー位置を見て、必要ならMSVCの `sizeof(T)` と実際の宣言・呼び出し元を照合する。

提出前はVisual StudioでDebug / Release x64を両方ビルドし、Releaseでタイトルから農場へ入り、種数・表示・戻る操作・終了を確認する。テスト合格は画面やGPU実測の代わりにならない。

## 前回の検証（2026-12-04）

| 対象 | 確認したこと |
| --- | --- |
| 状態・表示・農場 | 一括11組が合格。5状態×5入力、208か所のロード取消、HUDの320レイアウト、調整用JSONからの開始在庫、20種類の農場データ、時間送りなどを含む。 |
| 所有・解放 | Debug / Release x64をビルド。別エントリーポイントのRelease試験で実際に初期化・更新・描画し、タイトルと農場を4回切り替え、通常終了まで成功。元セーブは使っていない。 |
| ソース | 自作459ファイル。明示的なnew/delete式0、登録した型の値渡し29宣言・定義はレビュー済み。構文解析の未解決7ノードはWindows APIの宣言修飾と条件コンパイルを含む箇所。全型のABIやマクロ展開を網羅した証明ではない。 |

未検証：別PC、手動入力での通しプレイ、見た目の前後比較、GPU時間・VRAM・Descriptorの長時間測定。追加の資料提出やGitHub公開は別作業。

## 再提出する版の見分け方

ローカルで比較した `個人就職作品`（`a5bf8f6`）には、採点で指摘された `SceneManager` の生の生成・破棄とHUDの配列確保が残っている。`個人就職作品：プレイヤー操作`（今回の変更のベースは `a44a014`）には前記の所有権修正がある。**ベースコミットだけでは今回の再提出版にならない。** 提出する版を開き、次の3点を確認する。

| 課題 | レビュー時に開く箇所 | 見分けるポイント |
| --- | --- | --- |
| 01_03 | `MouseButtonEdges::Apply` と `FarmPlayFlow::Dispatch` | エンジン・アプリ両方で現在状態の仮想関数を呼ぶ。復帰時の解放と通常の解放は別の振る舞い。 |
| 02_04 | `MatrixMath::Dot` の2次元版、`Sprite::SetTextureRect`、`FarmArrivalPresentation.h` の `MixPose` | 座標2成分は値、読み取り専用のカメラ姿勢は `const&`。検査は引数を対象とし、出力引数やgetterの戻り値を巻き込まない。 |
| 02_05 | `Game::Initialize / Finalize`、`FarmHUD::TextRun::Initialize` | SceneManagerをGameが所有しFactoryより先に解放。文字Sprite配列は `make_unique<Sprite[]>`。 |

2026-12-05のローカル検証：最終差分でDebug / Release x64のビルドと上記一括12組が成功。自作459ファイルで明示的なnew/delete式0件、登録型の未確認の値渡し0件、検査対象の小型型のconst参照引数0件。構文解析には未解決7ノードがあり、全型のABI検証ではない。物理マウスでの再プレイ、外部提出・採点は行っていない。
