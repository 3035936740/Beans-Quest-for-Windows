"""Prepare assets from the user's APK. Python/FFmpeg are build tools only."""

import argparse
import gzip
import io
from pathlib import Path
import shutil
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "bin"


def prepare_icon(build, archive=None):
    icon = build / "game.ico"
    if archive is not None:
        members = set(archive.namelist())
        candidates = [
            f"res/drawable-{density}{suffix}/icon.png"
            for density in ("xxxhdpi", "xxhdpi", "xhdpi", "hdpi", "mdpi", "ldpi")
            for suffix in ("-v4", "")
        ] + ["res/drawable/icon.png"]
        source = next((name for name in candidates if name in members), None)
        if source is not None:
            from PIL import Image

            with Image.open(io.BytesIO(archive.read(source))) as image:
                image.convert("RGBA").save(
                    icon, sizes=[(16, 16), (32, 32), (48, 48)], bitmap_format="bmp"
                )

    if icon.is_file():
        (build / "game.rc").write_text('101 ICON "game.ico"\n', encoding="ascii")
    else:
        print("Warning: No game icon found. Supply Bean's Quest.apk to embed its launcher icon.")


def prepare_icon_only():
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    source = ROOT / "Bean's Quest.apk"
    if (build / "game.ico").is_file() or not source.is_file():
        prepare_icon(build)
        return
    with zipfile.ZipFile(source) as archive:
        prepare_icon(build, archive)


def main():
    (ROOT / "build").mkdir(exist_ok=True)
    out = OUT / "data"
    out.mkdir(parents=True, exist_ok=True)
    z = zipfile.ZipFile(ROOT / "Bean's Quest.apk")
    count = 0
    for name in z.namelist():
        if name.startswith("assets/Media/") and (
            name.endswith((".pgame", ".plevel", ".panims", ".ptex", ".ttf"))
            or name.startswith("assets/Media/Movies/")
            and name.endswith((".mp4", ".avi"))
        ):
            p = out / name.removeprefix("assets/")
            p.parent.mkdir(parents=True, exist_ok=True)
            b = z.read(name)
            b = gzip.decompress(b) if b[:2] == b"\x1f\x8b" else b
            if not p.exists() or p.read_bytes() != b:
                p.write_bytes(b)
            count += 1
    (OUT / "saves").mkdir(exist_ok=True)
    audio = out / "audio"
    audio.mkdir(exist_ok=True)
    import sys

    sys.path.insert(0, str(ROOT / "tools"))
    import resources

    # Parse the extracted project for sound identifiers and music names.
    r = resources.Reader((out / "Media/project.pgame").read_bytes())
    r.take(16)
    r.d()
    for _ in range(r.i()):
        r.q()
        r.s()
        r.d()
    sounds = r.d()
    tracks = {}
    for _ in range(r.i()):
        uid = r.q()
        file = r.s()
        r.d()
        tracks[str(uid)] = file
    ffmpeg = shutil.which("ffmpeg")
    # Movies copied above, or supplied in the runtime directory, stay byte-for-byte
    # original. The game plays MP4 directly; FFmpeg is for audio preparation only.
    for key, file in list(sounds.items()) + list(tracks.items()):
        target = audio / (key + ".wav")
        if target.exists():
            continue
        previous = ROOT / "dist/BeanQuest/data/audio" / (key + ".wav")
        if previous.exists():
            shutil.copy2(previous, target)
            continue
        if not ffmpeg:
            raise RuntimeError(
                "FFmpeg is required only for the first audio conversion. Install it or retain the prepared data/audio folder."
            )
        folder = "Samples" if file.endswith(".ogg") else "Music"
        source = ROOT / "build" / file
        source.write_bytes(z.read("assets/Media/" + folder + "/" + file))
        subprocess.run(
            [
                ffmpeg,
                "-v",
                "error",
                "-y",
                "-i",
                str(source),
                "-ac",
                "2",
                "-ar",
                "22050",
                "-c:a",
                "pcm_s16le",
                str(target),
            ],
            check=True,
        )
        source.unlink()
    prepare_icon(ROOT / "build", z)
    print(
        f"Prepared {count} original resource files and {len(sounds)+len(tracks)} PCM audio files in {OUT}"
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--icon-only", action="store_true", help="Prepare only the executable icon.")
    if parser.parse_args().icon_only:
        prepare_icon_only()
    else:
        main()
