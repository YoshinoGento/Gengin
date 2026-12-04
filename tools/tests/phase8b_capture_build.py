"""Build an isolated replay from retail objects, never patch the shipped executable.

Run in the project's VS x64 developer environment after building phase8b_retail.targets.
The switches for virtual input/focus and telemetry exist only in generated QA sources.
"""
from pathlib import Path
import os
import sys
import subprocess

ROOT = Path(__file__).resolve().parents[2]
PROJECT = ROOT / "project"
OUT = Path(os.environ.get("FARM_QA_BUILD_DIR", ROOT / "generated/phase8b/replay-build")).resolve()
RETAIL = os.environ.get("FARM_QA_RETAIL_BIN", "generated/phase8b/bin/CG2_00_01.exe")
OBJ = ROOT / "generated/obj/CG2_00_01/Release"
OUT.mkdir(parents=True, exist_ok=True)


def once(source, old, new):
    if source.count(old) != 1:
        raise ValueError("Retail source has changed; recheck hook: " + old)
    return source.replace(old, new)


def compile_unit(rel, edit):
    src = PROJECT / rel
    copy = OUT / src.name
    code = "#include <fstream>\n#include <cstdio>\n" + edit(src.read_text(encoding="utf-8-sig"))
    copy.write_text(code, encoding="utf-8")
    obj = copy.with_suffix(".obj")
    subprocess.run(["cl", "/nologo", "/c", "/O2", "/MT", "/EHsc", "/std:c++20",
                    "/utf-8", "/DNDEBUG", "/D_WINDOWS", "/D_UNICODE", "/DUNICODE",
                    *["/I" + str(p) for p in (src.parent, PROJECT, PROJECT/"engine",
                      PROJECT/"application", PROJECT/"externals/assimp/include")],
                    "/Fo" + str(obj), str(copy)], cwd=OUT, check=True)
    return obj


if len(sys.argv)>1:
    mode=sys.argv[1]
    if mode not in ("--bench","--player"): raise ValueError(mode)
    base=(OUT/"link.rsp").read_text(encoding="utf-8").splitlines()
    target=OUT/("FarmDemoBench.exe" if mode=="--bench" else "FarmGuide.exe")
    if mode=="--bench":
        obj=compile_unit(ROOT/"tools/tests/farm_meter_gpu.cpp",lambda s:s)
        base=[v for v in base if not v.upper().endswith('\\MAIN.OBJ"')]
        base.append('"'+str(obj)+'"')
    else:
        for rel in ("engine/io/Input.cpp","engine/base/WinApp.cpp",
                    "application/gameplay/GamePlaySessionSystem.cpp","application/farm/system/FarmRuntimeMenu.cpp"):
            src=PROJECT/rel
            ident=OUT/src.with_suffix(".obj").name
            # Keep the replay's objects for later bench rebuilds.
            retail=OUT/("Retail"+ident.name)
            previous=ident.read_bytes()
            try:
                production=compile_unit(rel,lambda s:s)
                retail.write_bytes(production.read_bytes())
            finally: ident.write_bytes(previous)
            base=[v.replace(str(ident),str(retail)) for v in base]
    base=[v for v in base if not v.startswith('"/MAP:')]
    spec=OUT/(target.stem+".rsp")
    spec.write_text('\n'.join('"/OUT:'+str(target)+'"' if v.startswith('"/OUT:') else v for v in base),encoding="utf-8")
    subprocess.run(["link","@"+str(spec)],cwd=OUT,check=True)
    sys.exit(0)


def virtual_input(s):
    start = s.index("void Input::Update()")
    end = s.index("bool Input::UpdateKeyboardState()", start)
    body = r"""
void Input::Update() {
    // Consult only this isolated run's route. Never move the system cursor.
    static std::ifstream route("qa-route.txt");
    static auto start = GetTickCount64();
    static unsigned long long due=0;
    static int x=0,y=0,button=0;
    static bool pending=false;
    constexpr int keys[]={DIK_P,DIK_RETURN,DIK_ESCAPE};
    keyboardState_.BeginFrame();
    for (int key:keys) keyboardState_.Apply(key,false);
    mouseEdges_.BeginFrame();
    mouseWheelDelta_=0;
    mouseEdges_.Apply(0,false);
    if(!pending) pending=bool(route >> due >> x >> y >> button);
    if(pending && GetTickCount64()-start>=due) {
        RECT r{};
        if(GetClientRect(winApp_->GetHwnd(), &r) && r.right>0 && r.bottom>0) {
            mousePosition_={float(x)*r.right/1280.f,float(y)*r.bottom/720.f};
            if(button==1) mouseEdges_.Apply(0,true);
            if(button==2) PostMessage(winApp_->GetHwnd(),WM_CLOSE,0,0);
            if(button>=3 && button<=5) keyboardState_.Apply(keys[button-3],true);
            if(button==6 || button==7) mouseWheelDelta_=button==6 ? 120 : -120;
        }
        pending=false;
    }
}
"""
    return s[:start] + body + s[end:]


def session(s):
    s = once(s, "runtimeWindow && GetForegroundWindow() == runtimeWindow->GetHwnd()",
             "runtimeWindow != nullptr")
    s = once(s, "!window || GetForegroundWindow() != window->GetHwnd() || layoutLibraryFrame_",
             "!window || layoutLibraryFrame_")
    anchor = "if (result.advanced) farmDocumentSystem_.MarkDirty();"
    return once(s, anchor, r"""
        if(result.advanced) {
            static std::ofstream out("qa-receipt.csv");
            static std::ofstream items("qa-items.csv");
            const auto flow=farmIrrigationSystem_.GetLastTileFlows(farmGrid_);
            const auto* bed=farmGrid_.GetTile(11);
            if(bed && flow.size()>11)
                out<<GetTickCount64()<<','<<farmDateSystem_.GetDay()<<','<<bed->moisture<<','
                   <<flow[11].soilReceived<<','<<flow[11].rainReceived<<','<<flow[11].soilDonor<<'\n';
            if(bed)
                items<<GetTickCount64()<<','<<farmEconomySystem_.GetMoney()<<','
                     <<farmEconomySystem_.GetFungicideCount()<<','<<bed->mold.protectedSeconds<<'\n';
        }
        """ + anchor)


replace = {}
for rel, edit in [
    ("engine/io/Input.cpp", virtual_input),
    ("application/gameplay/GamePlaySessionSystem.cpp", session),
    ("application/farm/system/FarmRuntimeMenu.cpp", lambda s: once(s,
        " && GetForegroundWindow()==fw->GetWinApp()->GetHwnd()", "")),
    ("engine/base/WinApp.cpp", lambda s: once(s, "ShowWindow(hwnd, SW_SHOW);",
        "ShowWindow(hwnd, SW_SHOWNOACTIVATE);")),
]:
    obj = compile_unit(rel, edit)
    replace[obj.name.lower()] = obj

# Controller/View are embedded by value. Old game objects can compile yet allocate
# yesterday's class size when the UI header changes. Recompile the retail callers too.
for src in (() if os.environ.get("FARM_QA_FRESH_RETAIL")=="1" else (PROJECT/"application").rglob("*.cpp")):
    if src.with_suffix(".obj").name.lower() in replace:
        continue
    content=src.read_text(encoding="utf-8-sig",errors="replace")
    if any(token in content for token in ('GamePlaySessionSystem.h"', 'FarmRuntimeController.h"',
           'FarmRuntimeUI.h"', 'FarmHUD.h"')):
        obj=compile_unit(src.relative_to(PROJECT),lambda s:s)
        replace[obj.name.lower()]=obj

# Use the object membership of the normal game, not the GPU-profiler entry point.
log = (OBJ/"CG2_00_01.tlog/link.command.1.tlog").read_text(encoding="utf-16").splitlines()
begin = next(i for i,l in enumerate(log) if l.upper().startswith('/OUT:') and
             ('/' + RETAIL).upper() in l.upper().replace('\\','/').replace('//','/'))
lines = [log[begin].rsplit('/MACHINE:X64 ',1)[1]]
for line in log[begin+1:]:
    if line.startswith('^') or line.startswith('/OUT:'):
        break
    lines.append(line)
objects = [Path(l.strip('" ')) for l in lines if l.lower().endswith(('.obj','.lib'))]
if not all(any(p.name.lower()==name for p in objects) for name in replace):
    raise ValueError("Retail link membership mismatch")
args = ['/NOLOGO','/SUBSYSTEM:WINDOWS','/LTCG','/OPT:REF','/OPT:ICF','/MAP:'+str(OUT/'replay.map'),
        '/OUT:' + str(OUT/'FarmReplay.exe'),
        '/LIBPATH:'+str(PROJECT/'externals/assimp/lib/Release'), 'assimp-vc143-mt.lib',
        'kernel32.lib','user32.lib','gdi32.lib','winspool.lib','comdlg32.lib','advapi32.lib',
        'shell32.lib','ole32.lib','oleaut32.lib','uuid.lib','odbc32.lib','odbccp32.lib',
        *[str(replace.get(p.name.lower(), p)) for p in objects]]
rsp=OUT/'link.rsp'
rsp.write_text('\n'.join('"'+a+'"' for a in args),encoding='utf-8')
subprocess.run(['link','@'+str(rsp)],cwd=OUT,check=True)
