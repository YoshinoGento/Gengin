# プレイヤー画面の文字画像

固定文・数字・大会札は花鳥風月 Regular（高矢）。配布するのは画像であり、ZIP・TTFのコピーやOSへの登録は不要。保存名などの自由入力には適用しない。指定ZIPには利用条件のテキストがないため、公開前に原配布元の条件を確認する。

制作時はPythonとPillowを使い、元のZIPを環境変数 `FARM_KATYOU_ZIP` で指定する（未指定時はホームの `Downloads/katyou.zip`）。リポジトリのルートで以下を実行する。

```powershell
python tools/generate_farm_runtime_labels.py --labels-only
python tools/ui/bake_farm_hud_text.py
python -c "import sys; sys.path.insert(0,'tools'); from generate_farm_runtime_assets import glyph_atlas; glyph_atlas()"
python tools/title/generate_title_text.py
python tools/title/generate_title_audio_settings.py
python tools/ui/make_first_person_hud.py
python -c "import sys; sys.path.insert(0,'tools/title'); import generate_contest_ceremony as c; c.signs(); c.crop_name_signs()"
```

通常のゲーム起動時にこれらを実行する必要はない。文字一覧の画像と生成された `FarmRuntimeLabels.h` は組で使い、変更後はゲームを再ビルドする。詳細HUDの `project/Resources/generated/text/hud_*.png` は既存のGit除外対象。別の作業環境から提出物を作る場合は再生成か、確認済みの画像の同梱が必要。
