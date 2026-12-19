"""构建时校验并解包 LVGL 源码。--pack 从原厂归档重建离线子集。"""
import gzip
import hashlib
import io
from pathlib import Path
import sys
import tarfile

ROOT = Path(__file__).resolve().parents[1]
REV = "c033a98afddd65aaafeebea625382a94020fe4a7"
UPSTREAM = "9c6f8230d0b0e11141aad8f047af699322dbd3d37b2c41170b1526c12d5dfbb3"
VENDOR = ROOT / "third_party/lvgl"
ARCHIVE = VENDOR / "lvgl-9.3.0-src.tar.gz"
TARGET = ROOT / "build" / ("lvgl-" + REV[:12])


def selected(name):
    if name in ("lvgl.h", "lv_version.h", "LICENCE.txt"):
        return True
    if not name.startswith("src/"):
        return False
    if name.endswith((".h", "LICENSE_TLSF.txt", "LICENSE_SPRINTF.txt")):
        return True
    if not name.endswith(".c"):
        return False
    src = name[4:]
    if src.startswith(("core/", "display/", "indev/", "misc/", "tick/", "stdlib/builtin/",
                       "libs/bin_decoder/", "widgets/label/", "widgets/image/")):
        return True
    if src in ("lv_init.c", "themes/lv_theme.c", "stdlib/lv_mem.c", "layouts/lv_layout.c", "osal/lv_os.c",
               "osal/lv_os_none.c", "font/lv_font.c", "font/lv_font_fmt_txt.c"):
        return True
    return str(Path(src).parent) in ("draw", "draw/sw", "draw/sw/blend")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def pack(path):
    if digest(path) != UPSTREAM:
        raise ValueError("LVGL 官方归档摘要不符")
    prefix = "lvgl-" + REV + "/"
    buf = io.BytesIO()
    with tarfile.open(path) as src, tarfile.open(fileobj=buf, mode="w") as dst:
        for member in src:
            name = member.name[len(prefix):]
            if member.isfile() and member.name.startswith(prefix) and selected(name):
                info = tarfile.TarInfo(name)
                info.size = member.size
                dst.addfile(info, src.extractfile(member))
    ARCHIVE.write_bytes(gzip.compress(buf.getvalue(), mtime=0))
    (VENDOR / "SHA256").write_text(digest(ARCHIVE) + "\n")


def prepare():
    if digest(ARCHIVE) != (VENDOR / "SHA256").read_text().strip():
        raise ValueError("LVGL 离线归档摘要不符")
    with tarfile.open(ARCHIVE) as src:
        files = []
        for member in src:
            name = Path(member.name)
            if not member.isfile() or name.is_absolute() or ".." in name.parts:
                raise ValueError(member.name)
            out = TARGET / name
            data = src.extractfile(member).read()
            if not out.is_file() or out.read_bytes() != data:
                out.parent.mkdir(parents=True, exist_ok=True)
                out.write_bytes(data)
            if out.suffix == ".c":
                files.append(out)
    return sorted(files)


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--pack":
        pack(Path(sys.argv[2]))
    print(";".join(p.as_posix() for p in prepare()))
