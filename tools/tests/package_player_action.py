"""Package the verified Release manifest; extract and hash every archived file."""
import hashlib
import json
import os
from pathlib import Path
import tempfile
from zipfile import ZipFile, ZIP_DEFLATED

from stage_normal_landscape import candidate, digest, root, safe_path

stem = "LE3C_28_ヨシノ_ゲント_水路農業"
folder = root / "generated/submissions/プレイヤーアクション_20261209"
qa = root / "generated/codex_checks/player_action_package"
guide = """水路農業　｜　要素別コンテスト「プレイヤーアクション」

ZIPをすべて展開してから Play.cmd を開いてください（Windows x64 / DirectX 12）。
タイトルの「やる前にこれを見てください」を閉じ、「畑デザイン」を選びます。

初めてなら「2 池のある土地から作る」。WASDで移動し、マウスで見回します。
飛行中は Space で上昇、Ctrl で下降。Tab で着地して、自分の作った道を歩けます。
5 を押して左ドラッグで小径を引き、Z で一筆取り消し。F7 で桟橋から見渡せます。
川や段々畑の作り方は「自由造園の遊び方.txt」をご覧ください。

F5 で土地に名前を付けて保存。Shift＋F5 は別保存、F9 は保存した土地の一覧です。
遊び終えたら Esc で「タイトルに戻る」を選んでください。自動保存はありません。
普通の農業ゲームも、タイトルの「はじめる」から遊べます。
"""


def main():
    folder.mkdir(parents=True, exist_ok=True)
    qa.mkdir(parents=True, exist_ok=True)
    rows = json.loads((candidate / "candidate.json").read_text(encoding="utf-8"))
    expected = {r["Path"]: r["SHA256"] for r in rows}
    if len(expected) != len(rows) or not {"Play.cmd", "SuiroNogyo.exe", "CREDITS.txt"} <= expected.keys():
        raise ValueError("unexpected package manifest")
    if expected["SuiroNogyo.exe"] != digest(root / "generated/outputs/Release/CG2_00_01.exe"):
        raise ValueError("stale Release executable")
    archive = folder / (stem + ".zip")
    if archive.exists():
        raise FileExistsError(archive)
    readme = guide.replace("\n", "\r\n").encode("utf-8-sig")
    with tempfile.TemporaryDirectory(dir=qa.parent) as work:
        tmp = Path(work) / "game.zip"
        with ZipFile(tmp, "x", ZIP_DEFLATED, compresslevel=6) as out:
            for name in expected:
                path = safe_path(candidate, name)
                if name == "README.txt":
                    out.writestr(name, readme)
                    expected[name] = hashlib.sha256(readme).hexdigest().upper()
                else:
                    out.write(path, name)
        if tmp.stat().st_size >= 3 * 1024 ** 3:
            raise ValueError("KamaBase size limit")
        with ZipFile(tmp) as game:
            if set(game.namelist()) != set(expected) or any(qa.iterdir()):
                raise ValueError("unexpected output or nonempty QA destination")
            game.extractall(qa)
        for name, sha in expected.items():
            if digest(safe_path(qa, name)) != sha:
                raise ValueError(name)
        os.rename(tmp, archive)
    print(f"Verified {len(expected)} entries; {archive.stat().st_size} bytes")


if __name__ == "__main__":
    main()
