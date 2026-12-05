"""Inspect owned C++ syntax, not vendored code or old submission copies."""
import argparse
from collections import Counter
from pathlib import Path
import sys

from tree_sitter import Language, Parser, Query, QueryCursor
import tree_sitter_cpp


ROOT = Path(__file__).resolve().parents[2]
LANG = Language(tree_sitter_cpp.language())
NODES = Query(LANG, """
    [(new_expression) (delete_expression)] @allocation
    [(parameter_declaration) (optional_parameter_declaration)] @parameter
    (ERROR) @unparsed
""")
LARGE = {"Vector3", "Vector4", "Quaternion", "Matrix4x4", "OverviewPose", "farm::OverviewPose",
         "Rect", "farmui::Rect", "fieldsign::Region", "OverviewFrame",
         "CarrotGrip", "FarmBrushContact", "FarmWeatherSystem::View", "FarmTimeAdvanceSystem::Context",
         "std::optional<Vector2>", "std::optional<FarmHarvestWeightReview>",
         "std::string", "std::wstring", "std::vector", "std::filesystem::path", "farmui::Request"}
SMALL = {"Vector2", "FarmInputContext", "std::array<uint8_t,4>",
         "std::array<std::uint8_t,4>", "std::array<bool,2>"}

# Keys identify individual parameters; adding another argument to a reviewed function is not exempt.
REVIEWED = {
    "EditorSettings.SetFontName.fontName", "FarmDocumentSystem.SetError.message",
    "FarmDocumentSystem.SetStatus.message", "FarmFeedbackSystem.Show.message",
    "FarmToolActionSystem.FarmTileBatchEditCommand.entries", "FarmRuntimeUI.IconButton.badge",
    "FarmRuntimeUI.Value.value", "FarmRuntimeUI.Metric.value", "GameObject.GameObject.name",
    "GameObject.SetName.name", "World.CreateObject.name",  # moved into owned storage
    "FarmRainGeometry.Build.cameraRight", "FarmOverviewCamera.FitFarmFollowCamera.minimum",
    "FarmOverviewCamera.FitFarmFollowCamera.maximum", "FarmRuntimeForecast.BedCorner.center",
    "TitleCelestialGeometry.MakeCelestialLighting.sunDirection",
    "TitleCelestialGeometry.MakeCelestialLighting.moonDirection", "Audio.MakePathCacheKey.path",
    "FarmWalkSystem.Enter.camera", "FarmStartPresentationSystem.Begin.initial",
    "FarmRuntimeController.Execute.request",  # own the click even if its source view is replaced
    "FarmStartPresentationSystem.Begin.final", "FarmStartPresentationSystem.BeginArrival.final",
}


def parameter_key(path, node):
    fn = node.parent.parent.child_by_field_name("declarator")
    name = node.child_by_field_name("declarator")
    if not fn or not name:
        return ""
    return ".".join((path.stem, fn.text.decode().split("::")[-1], name.text.decode()))


def inspect(tree):
    captures = QueryCursor(NODES).captures(tree.root_node)
    all_values = []
    small_refs = []
    for param in captures.get("parameter", []):
        ty = param.child_by_field_name("type")
        decl = param.child_by_field_name("declarator")
        if (ty and decl and decl.type in {"reference_declarator", "abstract_reference_declarator"}
                and decl.children[0].type == "&"
                and any(c.type == "type_qualifier" and c.text == b"const" for c in param.children)
                and "".join(ty.text.decode().split()) in SMALL):
            small_refs.append(param)
        if not ty or (decl and decl.type != "identifier"):
            continue  # Pointers, references, arrays and callbacks are not object copies.
        spelling = ty.text.decode("utf-8", "replace")
        all_values.append((param, spelling, spelling in LARGE or spelling.split("<")[0] in LARGE))
    return captures.get("allocation", []), all_values, small_refs, captures.get("unparsed", [])


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--parameters", action="store_true", help="list named copy candidates")
    cli.add_argument("--inventory", action="store_true", help="list every parsed by-value type, including aliases")
    cli.add_argument("--strict", action="store_true", help="fail on unreviewed named copy candidates")
    args = cli.parse_args()
    parser = Parser(LANG)
    fixture = parser.parse(b'void f(Vector3 a, const Vector3& b, Vector3* c, const Vector2& d, '
                           b'const std::array<uint8_t, 4>& rgba, Vector2& out, const Vector2* p2, int n=0) {'
                           b'// new int\n auto p = new int[n]; delete[] p; } '
                           b'struct X { X(const X&) = delete; };')
    ops, values, small_refs, errors = inspect(fixture)
    if errors or len(ops) != 2 or len(small_refs) != 2 or sum(large for _, _, large in values) != 1:
        raise RuntimeError("C++ parser fixture failed")

    types = Counter()
    allocations = candidates = unreviewed = small_ref_count = files = errors = 0
    for folder in ("application", "engine"):
        for path in sorted((ROOT / "project" / folder).rglob("*")):
            if path.suffix.lower() not in {".cpp", ".h", ".hpp", ".inl", ".cxx", ".cc"}:
                continue
            files += 1
            name = path.relative_to(ROOT).as_posix()
            ops, values, small_refs, holes = inspect(parser.parse(path.read_bytes()))
            allocations += len(ops)
            small_ref_count += len(small_refs)
            errors += len(holes)
            if args.strict or args.parameters:
                for param in sorted(small_refs, key=lambda n: n.start_byte):
                    print(f"{name}:{param.start_point.row+1}: small const reference: {param.text.decode()}")
            for node in sorted(ops, key=lambda n: n.start_byte):
                print(f"{name}:{node.start_point.row+1}: {node.type}")
            for param, spelling, large in sorted(values, key=lambda p: p[0].start_byte):
                types[spelling] += 1
                candidates += large
                new_copy = large and parameter_key(path, param) not in REVIEWED
                unreviewed += new_copy
                if large and (args.parameters or (new_copy and args.strict)):
                    print(f"{name}:{param.start_point.row+1}: {param.text.decode('utf-8', 'replace')}")
            if holes and args.inventory:
                print(f"{name}: parser ERROR at lines " + ", ".join(str(n.start_point.row+1) for n in holes))
    if args.inventory:
        for spelling, count in types.most_common():
            print(f"{count:5} {spelling}")
    print(f"files={files} explicit_new_delete={allocations} named_copy_candidates={candidates} "
          f"unreviewed={unreviewed} small_const_refs={small_ref_count} parser_error_nodes={errors} (not a semantic or macro-expanded audit)")
    return int(not files or allocations != 0 or (args.strict and (unreviewed != 0 or small_ref_count != 0)))


if __name__ == "__main__":
    sys.exit(main())
