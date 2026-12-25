"""The GDK's tools as a zip for Windows: builds them and packs them into dist/.

    python tools/pack_windows.py [--engine <folder>]

Makes dist/rastodon-tools-<version>-windows-x64.zip, with the version in the
file VERSION: unpack it anywhere and start m3d_viewer.exe. Nothing has to be
installed first; the C++ runtime is built in.

Needs Visual Studio (2019 or newer) with C++ and Python. The engine is the
rastodon folder in the repository, or the one named with --engine. What it builds
stays in dist/build, so the next time is quick.
"""
import argparse
import glob
import os
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIST = os.path.join(ROOT, "dist")
BUILD = os.path.join(DIST, "build")
with open(os.path.join(ROOT, "VERSION")) as f:
    VERSION = f.read().strip()
NAME = "rastodon-tools-%s-windows-x64" % VERSION
TOOLS = ["m3d_viewer"]

README = """Rastodon GDK tools for Windows, version %s

m3d_viewer.exe   shows .m3d models, one or a whole folder of them: their
                 materials, textures, animations, bones and size.

Start it and choose File > Open a model or a folder..., or drop a model or a
folder on m3d_viewer.exe. It needs OpenGL 3.3.

How to use it:  https://raster-realms.github.io/Rastodon-Game-Development-Kit/tools.html
The source:     https://github.com/raster-realms/Rastodon-Game-Development-Kit

The licences of the tools and of the libraries in them are in licences/.
"""


def find_cmake():
    """The newest Visual Studio's own CMake, which surely knows it; or the PATH's."""
    vswhere = os.path.join(os.environ.get("ProgramFiles(x86)", ""), "Microsoft Visual Studio", "Installer", "vswhere.exe")
    if os.path.exists(vswhere):
        studio = subprocess.run([vswhere, "-latest", "-products", "*", "-property", "installationPath"],
                                capture_output=True, text=True).stdout.strip()
        found = os.path.join(studio, "Common7", "IDE", "CommonExtensions", "Microsoft", "CMake", "CMake", "bin", "cmake.exe")
        if studio and os.path.exists(found):
            return found
    return shutil.which("cmake") or sys.exit("CMake is not in the PATH, nor with Visual Studio")


def build(engine):
    cmake = find_cmake()
    # (the engine's checks name their source files: without the folders of this computer)
    os.environ["CL"] = " ".join('/d1trimfile:"%s\\\\"' % folder for folder in (engine, ROOT))
    os.environ["MSBUILDDISABLENODEREUSE"] = "1"
    subprocess.run([cmake, "-S", ROOT, "-B", BUILD, "-A", "x64", "-DRASTODON_TOOLS=ON", "-DRASTODON_DIR=" + engine.replace("\\", "/"),
                    "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded"], check=True)
    subprocess.run([cmake, "--build", BUILD, "--config", "Release", "--target"] + TOOLS + ["--parallel"], check=True)


def comment_at_top(path):
    """The comments a file starts with: where some libraries keep their licence."""
    with open(path, encoding="utf-8", errors="replace") as f:
        return re.match(r"(?:\s*/\*.*?\*/)+", f.read(), re.S).group(0).strip() + "\n"


def licences(engine):
    """What goes into licences/: {name: text}."""
    core = os.path.join(ROOT, "tools", "editor_core", "3rdparty")
    files = {
        "Rastodon GDK.txt": os.path.join(ROOT, "LICENSE"),
        "Rastodon Game Engine.txt": os.path.join(engine, "LICENSE"),
        "The engine's libraries.md": os.path.join(engine, "THIRD_PARTY.md"),
        "Dear ImGui.txt": os.path.join(core, "imgui", "LICENSE.txt"),
        "ImGuizmo.txt": os.path.join(core, "imgizmo", "LICENSE"),
        "SDL2.txt": os.path.join(engine, "platforms", "common", "3rdparty", "SDL2", "win", "COPYING.txt"),
        "dirent.txt": os.path.join(engine, "engine", "3rdparty", "dirent", "LICENSE"),
        "jsmn.txt": os.path.join(engine, "engine", "3rdparty", "jsmn", "LICENSE"),
        "jsmnpp.txt": os.path.join(engine, "engine", "data", "json", "jsmnpp.LICENSE"),
        "kuba zip.txt": os.path.join(engine, "engine", "3rdparty", "kuba_zip", "UNLICENSE"),
        "ReactPhysics3D.txt": os.path.join(engine, "engine", "memory", "LICENSE.txt"),
        "cannon.js.txt": os.path.join(engine, "engine", "physics", "LICENSE.txt"),
    }
    texts = {}
    for name, path in files.items():
        with open(path, encoding="utf-8", errors="replace") as f:
            texts[name] = f.read()
    texts["GLEW.txt"] = comment_at_top(os.path.join(engine, "platforms", "gles", "3rdparty", "glew", "win", "include", "GL", "glew.h"))
    texts["Model 3D.txt"] = comment_at_top(os.path.join(engine, "engine", "3rdparty", "m3d", "m3d.h"))
    return texts


def pack(engine):
    files = []
    for tool in TOOLS:
        # (the DLLs are put beside each program by rastodon_copy_runtime_dlls)
        folder = os.path.join(BUILD, "tools", "Release")
        files.append(os.path.join(folder, tool + ".exe"))
        files += [f for f in glob.glob(os.path.join(folder, "*.dll")) if f not in files]
    for f in files:
        with open(f, "rb") as program:
            if os.path.expanduser("~").encode().lower() in program.read().lower():
                sys.exit("%s names a folder of this computer: remove dist/build and try again" % f)
    out = os.path.join(DIST, NAME + ".zip")
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f in files:
            z.write(f, NAME + "/" + os.path.basename(f))
        z.writestr(NAME + "/README.txt", (README % VERSION).replace("\n", "\r\n"))
        for name, text in sorted(licences(engine).items()):
            z.writestr(NAME + "/licences/" + name, text)
    with zipfile.ZipFile(out) as z:
        for f in z.infolist():
            print("%9d  %s" % (f.file_size, f.filename))
    print("%s: %.1f MB" % (os.path.relpath(out, ROOT), os.path.getsize(out) / 1048576.0))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--engine", default=os.path.join(ROOT, "rastodon"), help="the engine's folder")
    engine = os.path.abspath(parser.parse_args().engine)
    if not os.path.exists(os.path.join(engine, "engine", "engine.h")):
        sys.exit("The engine is not in %s: name its folder with --engine" % engine)
    build(engine)
    pack(engine)


if __name__ == "__main__":
    main()
