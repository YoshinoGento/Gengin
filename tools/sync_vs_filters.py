"""Rebuild the game's Solution Explorer tree from the explicit vcxproj items."""
import argparse
from pathlib import Path, PureWindowsPath
import uuid
import xml.etree.ElementTree as ET

PROJECT = Path(__file__).resolve().parents[1] / "project" / "CG2_00_01.vcxproj"
NS = "http://schemas.microsoft.com/developer/msbuild/2003"
FILE_KINDS = {"ClCompile", "ClInclude", "FxCompile", "None", "Text", "ResourceCompile", "Image", "CustomBuild", "Natvis"}


def render(project):
    tree = ET.parse(project)
    items = sorted({(e.tag.split("}")[-1], e.attrib["Include"])
                    for e in tree.findall(f"./{{{NS}}}ItemGroup/*[@Include]")
                    if e.tag.split("}")[-1] in FILE_KINDS})
    parents = {str(p) for _, name in items for p in PureWindowsPath(name).parents if str(p) != "."}
    root = ET.Element("Project", ToolsVersion="4.0", xmlns=NS)
    definitions = ET.SubElement(root, "ItemGroup")
    for folder in sorted(parents):
        element = ET.SubElement(definitions, "Filter", Include=folder)
        guid = uuid.uuid5(uuid.NAMESPACE_URL, "CG2_00_01/filter/" + folder)
        ET.SubElement(element, "UniqueIdentifier").text = "{" + str(guid).upper() + "}"
    files = ET.SubElement(root, "ItemGroup")
    for kind, name in items:
        element = ET.SubElement(files, kind, Include=name)
        parent = str(PureWindowsPath(name).parent)
        if parent != ".":
            ET.SubElement(element, "Filter").text = parent
    ET.indent(root, "  ")
    return ET.tostring(root, encoding="unicode", xml_declaration=True) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    target = PROJECT.with_suffix(".vcxproj.filters")
    expected = render(PROJECT)
    if args.check:
        if target.read_text(encoding="utf-8-sig") != expected:
            parser.exit(1, "Filters differ from project items. Run tools/sync_vs_filters.py.\n")
    else:
        target.write_text(expected, encoding="utf-8", newline="\n")
