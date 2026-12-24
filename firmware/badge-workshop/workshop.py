# /// script
# requires-python = ">=3.11"
# dependencies = ["pillow==11.3.0"]
# ///
"""直接生成名片 PNG，或编译课堂 C 代码运行交互预览与自检。"""
import argparse
import ctypes
import json
import io
from tools.card_image import card_image, generate
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
from html.parser import HTMLParser
from http.server import BaseHTTPRequestHandler, HTTPServer

ROOT = Path(__file__).resolve().parent
PAGE = ROOT / "host/index.html"
TIMEOUT_SECONDS = 60


class Workshop:
    def __init__(self, folder):
        compiler = os.environ.get("CC") or next(
            (path for name in ("cc", "gcc", "clang") if (path := shutil.which(name))), None)
        if not compiler:
            raise SystemExit("交互预览和自检需要本机 C 编译器。只看名片请运行 uv run workshop.py card。")
        suffix = ".dll" if os.name == "nt" else ".dylib" if sys.platform == "darwin" else ".so"
        lib = Path(folder) / ("workshop" + suffix)
        mode = ["-dynamiclib"] if sys.platform == "darwin" else ["-shared"]
        if os.name != "nt":
            mode.append("-fPIC")
        self.folder = Path(folder)
        self.compiler = compiler
        card_source = self.folder / "card_data.c"
        picture = generate(card_source)
        stream = io.BytesIO()
        picture.save(stream, format="PNG")
        self.png = stream.getvalue()
        subprocess.run([compiler, "-std=c99", "-Wall", "-Wextra", "-Werror", *mode,
                        "-Imain", "-Iboards/hispark_badge", str(card_source), "host/exchange.c",
                        "host/bridge.c", "-o", str(lib)], cwd=ROOT, check=True)
        self.lib = ctypes.CDLL(str(lib))
        for name in ("state", "name", "tag", "topic", "icon"):
            getattr(self.lib, "demo_" + name).restype = ctypes.c_char_p
        self.lib.demo_icon.argtypes = [ctypes.c_int]
        self.lib.demo_id.restype = ctypes.c_uint32
        self.lib.demo_event.argtypes = [ctypes.c_char_p, ctypes.c_uint32]
        self.lib.demo_reset.restype = None
        self.lib.demo_reset()
        self.deadline = None
        self.message = "找到同桌的小林了，可以发邀请。"
        self.card = {key: getattr(self.lib, "demo_" + key)().decode()
                     for key in ("name", "tag", "topic")}
        self.card["icon"] = [self.lib.demo_icon(i).decode() for i in range(7)]
        if not all(re.fullmatch("[01]{7}", row) for row in self.card["icon"]):
            raise ValueError("像素图需要七行，每行七个 0 或 1。")
        self.card.update(width=self.lib.demo_width(), height=self.lib.demo_height())

    def snapshot(self):
        if self.deadline is not None and time.monotonic() >= self.deadline:
            self.apply("timeout", self.lib.demo_id())
        return dict(state=self.lib.demo_state().decode(), invitation=self.lib.demo_id(),
                    count=self.lib.demo_cards(), message=self.message, card=self.card)

    def apply(self, event, invitation):
        before = self.lib.demo_state().decode()
        current = self.lib.demo_id()
        if not self.lib.demo_event(event.encode(), invitation):
            raise ValueError("未知操作")
        after = self.lib.demo_state().decode()
        if invitation != current:
            return
        if before != "wait_peer" and after == "wait_peer":
            self.deadline = time.monotonic() + TIMEOUT_SECONDS
            self.message = "等小林回应。请两人核对短码。"
        elif before == "wait_peer" and after != before:
            self.deadline = None
            self.message = {"accept": "已与小林交换名片。", "cancel": "已取消，可以重新邀请。",
                            "decline": "小林婉拒了，可以重新邀请。", "timeout": "邀请已超时，请再发一次。"}[event]
        elif event == "write_ok" and after == "wait_peer":
            self.message = "邀请已写入，小林还没有回应。"


class Buttons(HTMLParser):
    def __init__(self):
        super().__init__()
        self.events = set()

    def handle_starttag(self, tag, attrs):
        if tag == "button":
            self.events.add(dict(attrs).get("data-event"))


def check_radio_pair(demo):
    flags = [demo.compiler, "-std=c99", "-Wall", "-Wextra", "-Werror", "-Imain", "-Idrivers", "-Iradio", "-Itests/port"]
    objects = []
    for prefix in ("a", "b"):
        obj = demo.folder / (prefix + "_radio.o")
        exports = {name: prefix + "_" + suffix for name, suffix in (
            ("radio_share", "share"), ("radio_browse", "browse"), ("radio_selected", "selected"),
            ("radio_people", "people"), ("radio_command", "command"), ("radio_tick", "tick"), ("radio_enqueue", "enqueue"),
            ("radio_engaged", "engaged"), ("radio_led", "led"), ("radio_address", "address"), ("badge_pixels", "pixels"))}
        subprocess.run([*flags, *(f"-D{k}={v}" for k, v in exports.items()),
                        "-c", "radio/radio.c", "-o", str(obj)], cwd=ROOT, check=True)
        objects.append(str(obj))
    exe = demo.folder / ("radio_pair.exe" if os.name == "nt" else "radio_pair")
    subprocess.run([*flags, *objects, "radio/presence.c", "radio/card_transfer.c", "tests/radio_pair.c", "-o", str(exe)],
                   cwd=ROOT, check=True)
    subprocess.run([str(exe)], check=True)


def check_ui(demo):
    """用实际 LVGL 软件绘制核对调色板、行跨度、分块提交和按键焦点。"""
    from tools.lvgl_source import TARGET, prepare
    from PIL import Image

    ui = demo.folder / "ui_data.c"
    subprocess.run([sys.executable, "tools/ui_assets.py", str(ui)], cwd=ROOT, check=True)
    exe = demo.folder / ("test-ui.exe" if os.name == "nt" else "test-ui")
    # 使用响应文件，避免 Windows 长路径和命令行长度限制。
    sources = demo.folder / "lvgl.rsp"
    sources.write_text("".join(f'"{p.relative_to(ROOT).as_posix()}"\n' for p in prepare()), encoding="utf-8")
    subprocess.run([demo.compiler, "-std=c11", "-Iui", "-Iradio", "-Imain", "-Idrivers", "-I" + str(TARGET),
                    "tests/ui.c", "ui/badge_ui.c", str(ui), str(demo.folder / "card_data.c"),
                    "@" + str(sources), "-o", str(exe)], cwd=ROOT, check=True)
    frames = demo.folder / "ui.bin"
    result = subprocess.run([str(exe), str(frames)], cwd=ROOT, check=False, timeout=20,
                            stderr=subprocess.STDOUT, stdout=subprocess.PIPE)
    print(result.stdout.decode("utf8", "replace").strip())
    result.check_returncode()
    data = frames.read_bytes()
    if len(data) != 11 * 5000:
        raise RuntimeError("LVGL 预览帧长度异常")
    preview = Image.new("1", (824, 616), 1)
    for i in range(11):
        page = Image.frombytes("1", (200, 200), data[i * 5000:(i + 1) * 5000])
        preview.paste(page, (208 * (i % 4), 208 * (i // 4)))
    preview.save(ROOT / "build/ui-preview.png")


def checks(demo, lesson):
    check_ui(demo)
    for name, sources in (("drivers", ["drivers/keys.c", "drivers/gauge.c"]), ("epd_partial", [])):
        test = demo.folder / (name + (".exe" if os.name == "nt" else ""))
        subprocess.run([demo.compiler, "-std=c99", "-Wall", "-Wextra", "-Werror", "-Idrivers", "-Imain", "-Iboards",
                        f"tests/{name}.c", *sources, "drivers/epd.c",
                        str(demo.folder / "card_data.c"), "-o", str(test)], cwd=ROOT, check=True)
        subprocess.run([str(test)], check=True)
        if name == "epd_partial":
            for wave in ("otp2", "pulse9", "clean"):
                subprocess.run([str(test), wave], check=True)
            # 实验表只在独立的主机模拟进程中启用，不改变固件编译选项。
            lab = test.with_name("clean_candidate" + test.suffix)
            subprocess.run([demo.compiler, "-std=c99", "-Wall", "-Wextra", "-Werror",
                            "-DBADGE_ENABLE_CLEAN_FAST=1", "-Idrivers", "-Imain", "-Iboards",
                            "tests/epd_partial.c", "drivers/epd.c",
                            str(demo.folder / "card_data.c"), "-o", str(lab)], cwd=ROOT, check=True)
            subprocess.run([str(lab), "clean"], check=True)
    check_radio_pair(demo)
    def expect(state, count):
        actual = demo.snapshot()
        if (actual["state"], actual["count"]) != (state, count):
            raise AssertionError(actual)

    expect("nearby", 0)
    demo.apply("invite", 0)
    demo.apply("invite", 1)
    demo.apply("write_ok", 1)
    expect("wait_peer", 0)
    demo.apply("decline", 1)
    expect("nearby", 0)
    demo.apply("invite", 1)
    demo.apply("accept", 1)  # 上轮迟到的接受
    expect("wait_peer", 0)
    demo.apply("cancel", 2)
    expect("nearby", 0)
    demo.apply("invite", 2)
    demo.deadline = time.monotonic() - 1
    expect("nearby", 0)
    demo.apply("invite", 3)
    demo.apply("accept", 4)
    demo.apply("accept", 4)
    expect("exchanged", 1)
    demo.apply("invite", 4)
    demo.apply("accept", 5)
    expect("exchanged", 1)
    print("PASS  名片点阵、双人确认、婉拒、取消、超时、迟到回复和重复接受")
    if lesson:
        buttons = Buttons()
        buttons.feed(PAGE.read_text(encoding="utf-8"))
        if "decline" not in buttons.events:
            raise SystemExit("练习未完成：请在同桌一侧加入 data-event=\"decline\" 的按钮。")
        print("PASS  婉拒按钮已接到交换逻辑。请在浏览器中换手试一次。")


def serve(demo, port):
    class Handler(BaseHTTPRequestHandler):
        def reply(self, status, body, kind):
            self.send_response(status)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def snapshot(self):
            self.reply(200, json.dumps(demo.snapshot(), ensure_ascii=False).encode(),
                       "application/json; charset=utf-8")

        def do_GET(self):
            if self.path == "/":
                self.reply(200, PAGE.read_bytes(), "text/html; charset=utf-8")
            elif self.path == "/card.png":
                self.reply(200, demo.png, "image/png")
            elif self.path == "/face.svg":
                self.reply(200, (ROOT / "host/core-face.svg").read_bytes(), "image/svg+xml")
            elif self.path == "/state":
                self.snapshot()
            else:
                self.send_error(404)

        def do_POST(self):
            if self.path != "/event":
                return self.send_error(404)
            origin = self.headers.get("Origin")
            allowed = {f"http://{host}:{self.server.server_port}" for host in ("127.0.0.1", "localhost")}
            if origin not in (None, *allowed) or self.headers.get_content_type() != "application/json":
                return self.send_error(403)
            try:
                size = int(self.headers.get("Content-Length", "0"))
                if not 0 < size <= 512:
                    raise ValueError()
                value = json.loads(self.rfile.read(size))
                invitation, event = value["invitation"], value["event"]
                if type(invitation) is not int or not 0 <= invitation <= 0xFFFFFFFF or not isinstance(event, str):
                    raise ValueError()
                demo.snapshot()  # 点击到达时，先关掉已经过期的邀请
                demo.apply(event, invitation)
                self.snapshot()
            except (KeyError, ValueError, TypeError):
                self.send_error(400)

        def log_message(self, *_args):
            pass

    with HTTPServer(("127.0.0.1", port), Handler) as server:
        print(f"打开 http://127.0.0.1:{server.server_port} ，按 Ctrl+C 停止。", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", nargs="?", default="preview", choices=("card", "preview", "check", "check-lesson"),
                        help="card 直接生成名片 PNG，preview 和 check 等操作需要本机 C 编译器")
    parser.add_argument("--port", type=int, default=8765)
    args = parser.parse_args()
    # Windows 进程退出前不能删除已加载的 DLL；放入工程自己的 build 目录。
    cache = ROOT / "build"
    cache.mkdir(exist_ok=True)
    if args.action == "card":
        # 直接复用固件的位图生成器，在加载本机 C 动态库之前返回。
        _, page = card_image()
        destination = cache / "card.png"
        page.save(destination)
        print(destination.relative_to(ROOT))
        return
    with tempfile.TemporaryDirectory(dir=cache, ignore_cleanup_errors=True) as folder:
        demo = Workshop(folder)
        if args.action == "preview":
            serve(demo, args.port)
        else:
            checks(demo, args.action == "check-lesson")


if __name__ == "__main__":
    main()
