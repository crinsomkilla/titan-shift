"""Compare a player source ZIP with its checkout. No game, build or extraction."""
from pathlib import Path, PurePosixPath
import stat
import sys
from xml.etree import ElementTree as ET
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
PROJECT = "TitanShift.vcxproj"
NS = "{http://schemas.microsoft.com/developer/msbuild/2003}"


def check(condition, message):
    if not condition:
        raise ValueError(message)


def verify_project(data):
    project = ET.fromstring(data)
    imports = [item.get("Project") for item in project.iter(NS + "Import")]
    expected = [r"$(VCTargetsPath)\Microsoft.Cpp." + filename
                for filename in ("Default.props", "props", "targets")]
    check(imports == expected, "Unexpected project imports")
    for tag in ("Exec", "Target", "UsingTask", "PreBuildEvent", "PostBuildEvent",
                "PreLinkEvent", "CustomBuild", "CustomBuildStep"):
        check(project.find(".//" + NS + tag) is None, "Unexpected build action " + tag)
    for tag, wanted in (("ProjectConfiguration", "Release|x64"),
                        ("ClCompile", r"src\dllmain.cpp"),
                        ("ResourceCompile", r"src\version.rc")):
        items = [e.get("Include") for e in project.iter(NS + tag) if e.get("Include")]
        check(items == [wanted], "Unexpected " + tag)
    for key, value in (("ConfigurationType", "DynamicLibrary"), ("TargetName", "dinput8"),
                       ("OutDir", "$(ProjectDir)release\\"), ("RuntimeLibrary", "MultiThreaded")):
        check(project.findtext(".//" + NS + key) == value, "Unexpected " + key)
    definitions = project.findtext(".//" + NS + "PreprocessorDefinitions", "")
    check("TITAN_RELEASE" in definitions.split(";"), "Missing release build flag")


def verify(archive):
    expected = {PROJECT, "LICENSE", "README.md", "COMBAT.md", "KNOWN_ISSUES.md", "pace.bin"}
    expected.update("src/" + f.name for f in (ROOT / "src").iterdir()
                    if f.is_file() and (f.suffix in (".inc", ".h") or
                    f.name in ("dllmain.cpp", "vfx.hlsl", "version.rc")))
    seen = set()
    prefix = None
    with ZipFile(archive) as z:
        for item in z.infolist():
            parts = PurePosixPath(item.filename).parts
            check(parts and parts[0] not in ("/", "..") and ".." not in parts and
                  "\\" not in item.filename and ":" not in item.filename, "Unsafe ZIP path")
            check(not stat.S_ISLNK(item.external_attr >> 16), "Unexpected symlink")
            prefix = prefix or parts[0]
            check(prefix == parts[0], "Multiple root folders")
            if item.is_dir():
                continue
            name = "/".join(parts[1:])
            check(name in expected and name not in seen, "Unexpected or duplicate file " + name)
            original = (ROOT / name).read_bytes()
            check(item.file_size <= len(original) * 2, "Unexpected size for " + name)
            contents = z.read(item)
            if name != "pace.bin":
                original = original.replace(b"\r\n", b"\n")
                contents = contents.replace(b"\r\n", b"\n")
            check(contents == original, "Different contents for " + name)
            if name == PROJECT:
                verify_project(contents)
            seen.add(name)
    check(seen == expected, "Missing files: " + str(sorted(expected - seen)))
    print("PASS: %d player files, release project and no extra tools or scripts" % len(seen))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python test/player_zip.py <source.zip>")
    verify(sys.argv[1])
