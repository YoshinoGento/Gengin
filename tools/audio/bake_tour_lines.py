"""Offline road dialogue: atlas row, actor and PCM duration share one source."""
import io
import json
from pathlib import Path
import sys
import wave

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
CORE = ROOT / 'generated/tools/voicevox_0_17_1'
OUT = ROOT / 'project/Resources/farm/farmer/voice'
HEADER = ROOT / 'project/application/farm/data/FarmTourClips.h'
ACTORS = [(10001, .97, 1.04), (10000, 1.08, 1.18), (10002, 1.01, .97)]


def main():
    sys.path.insert(0, str(CORE / 'python'))
    from voicevox_core.blocking import Onnxruntime, OpenJtalk, Synthesizer, VoiceModelFile
    runtime = CORE / 'runtime'
    rt = Onnxruntime.load_once(filename=str(runtime/'onnxruntime/lib/voicevox_onnxruntime.dll'))
    dictionary = OpenJtalk(runtime/'dict/open_jtalk_dic_utf_8-1.11')
    groups = json.loads((ROOT/'tools/title/farm_tour_lines.json').read_text(encoding='utf-8'))
    OUT.mkdir(parents=True, exist_ok=True)
    rows = []
    with Synthesizer(rt, dictionary, acceleration_mode='CPU', cpu_num_threads=4) as engine:
        with VoiceModelFile.open(runtime/'models/vvms/n0.vvm') as model:
            engine.load_voice_model(model)
        for actor, lines in zip(ACTORS, groups, strict=True):
            assert len(lines) == 4
            style, speed, inflection = actor
            for pair in lines:
                text = ''.join(pair)
                for word, reading in [('前腕','ぜんわん'),('畝','うね'),('鍬','くわ'),('米俵','こめだわら')]:
                    text = text.replace(word, reading)
                q = engine.create_audio_query(text, style)
                q.speed_scale, q.intonation_scale = speed, inflection
                q.pre_phoneme_length, q.post_phoneme_length = .04, .08
                with wave.open(io.BytesIO(engine.synthesis(q, style))) as src:
                    assert (src.getframerate(), src.getnchannels(), src.getsampwidth()) == (24000, 1, 2)
                    pcm = np.frombuffer(src.readframes(src.getnframes()), '<i2').astype(float)
                voiced = np.flatnonzero(np.abs(pcm) > 40)
                pcm = pcm[max(0, voiced[0]-400):voiced[-1]+481]
                pcm *= min(4600/np.sqrt(np.mean(pcm**2)), 29000/np.max(np.abs(pcm)))
                name = f'road_{len(rows):02}.wav'
                with wave.open(str(OUT/name), 'wb') as out:
                    out.setparams((1,2,24000,0,'NONE','not compressed'))
                    out.writeframes(np.rint(pcm).astype('<i2').tobytes())
                rows.append(f'    {{"{name}", {len(pcm)/24000:.6f}f}},')
    HEADER.write_text('#pragma once\n#include <array>\nnamespace farm::tour {\n'
        'struct Clip { const char* file; float seconds; };\n'
        'inline constexpr std::array<Clip,12> clips{{\n'+'\n'.join(rows)+'\n}};\n}\n', encoding='ascii')


if __name__ == '__main__':
    main()
