# SPDX-License-Identifier: MPL-2.0
"""The desktop build as NBT Manager starts it: the health check without a
window, a user launch under Xvfb with the iDrive controller's socket; the
signed package's declaration; the notices being current."""

import os
from pathlib import Path
import re
import select
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
APP = Path(os.environ.get("NBT_AURA_APP", ROOT / "build/nbt-aura-host"))
MGR_DIR = Path(os.environ.get("NBT_MGR_DIR", ROOT.parent / "manager"))
SDK_DIR = Path(os.environ.get("NBT_SDK_DIR", ROOT.parent / "sdk"))
FORM = os.environ.get("NBT_APP_FORM", "module")  # the Makefile's FORM

PUSH, BACK = 1 << 0, 1 << 2  # the SDK's nbt/controller_wire.h


def controller_state(sequence, keys=0, rotation=0):
    return struct.pack("<BBBBIIi", 0x43, 1, 1, 0, sequence, keys, rotation)


class Knob:
    """The iDrive controller as the driver uses it: a state per datagram, its
    sequence counted and its rotation summed, as the wire has them."""

    def __init__(self, sock):
        self.sock, self.sequence, self.rotation = sock, 0, 0
        self.send()  # keys count once all were seen up

    def send(self, keys=0):
        self.sequence += 1
        self.sock.send(controller_state(self.sequence, keys, self.rotation))

    def turn(self, detents):
        self.rotation += detents
        self.send()

    def tap(self, key):
        self.send(key)
        time.sleep(0.1)
        self.send()


def sdk_has_cpu_frames():
    """Whether the SDK the app was built with can show a window without OpenGL."""
    header = SDK_DIR / "include/nbt/app/video.hpp"
    return header.exists() and "NBT_VIDEO_CPU_FRAMES" in header.read_text()


def package_settings():
    """The settings release/package.args declares: key -> (default, choices)."""
    lines = (ROOT / "release/package.args").read_text().splitlines()
    found = {}
    for flag, value in zip(lines, lines[1:]):
        if flag == "--setting":
            key, _label, default, choices = value.split("|")
            found[key] = (default, choices.split(","))
    return found


def xvfb(framebuffer_dir):
    r, w = os.pipe()
    proc = subprocess.Popen(
        ["Xvfb", "-displayfd", str(w), "-screen", "0", "1280x480x24", "-nolisten", "tcp",
         "-fbdir", str(framebuffer_dir)],
        pass_fds=(w,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(w)
    number = b""
    while not number.endswith(b"\n"):
        ready, _, _ = select.select([r], [], [], 10)
        chunk = os.read(r, 1) if ready else b""
        if not chunk:
            break
        number += chunk
    os.close(r)
    return proc, ":" + number.decode().strip()


class Screen:
    """What the X server shows now, from its framebuffer file (XWD: a header
    of big-endian words, a colour table, then rows of B, G, R and a byte)."""

    def __init__(self, framebuffer_dir):
        data = (Path(framebuffer_dir) / "Xvfb_screen0").read_bytes()
        header = struct.unpack(">25I", data[:100])
        assert (header[4], header[5], header[11]) == (1280, 480, 32), header
        self.pitch, start = header[12], header[0] + header[19] * 12
        self.pixels = data[start:start + self.pitch * 480]

    def part(self, x0, y0, x1, y1):
        """The B, G and R bytes of a rectangle."""
        rows = (self.pixels[y * self.pitch + x0 * 4:y * self.pitch + x1 * 4] for y in range(y0, y1))
        data = bytearray(b"".join(rows))
        del data[3::4]
        return data

    def furthest(self, other, *box):
        """The largest difference of a channel in a rectangle, of 255."""
        return max(abs(a - b) for a, b in zip(self.part(*box), other.part(*box)))

    def mean(self):
        data = self.part(0, 0, 1280, 480)
        return [sum(data[i::3]) / (1280 * 480) for i in range(3)]


class App:
    """The application, its log (standard error) read by line."""

    def __init__(self, env, args=(), pass_fds=()):
        full = {k: v for k, v in os.environ.items() if not k.startswith("NBT_")}
        full.update(env)
        self.proc = subprocess.Popen([str(APP), *args], stdout=subprocess.DEVNULL,
                                     stderr=subprocess.PIPE, env=full, pass_fds=pass_fds)
        self.lines, self.seen, self.buf = [], [], b""

    def wait(self, pattern, timeout=20.0):
        regex, deadline = re.compile(pattern), time.monotonic() + timeout
        while True:
            while b"\n" in self.buf:
                raw, self.buf = self.buf.split(b"\n", 1)
                line = raw.decode(errors="replace")
                self.lines.append(line)
                self.seen.append(line)
            for i, line in enumerate(self.lines):
                if regex.search(line):
                    del self.lines[: i + 1]
                    return line
            fd = self.proc.stderr.fileno()
            left = deadline - time.monotonic()
            ready, _, _ = select.select([fd], [], [], max(0.0, left)) if left > 0 else ([], [], [])
            chunk = os.read(fd, 4096) if ready else b""
            if not chunk:
                raise AssertionError(f"no line matching {pattern!r}; saw {self.seen[-30:]!r}")
            self.buf += chunk

    def drain(self):
        """Forgets what was logged up to now, so the next wait() is about what
        comes after this moment and not about a line waiting from before."""
        fd = self.proc.stderr.fileno()
        while select.select([fd], [], [], 0)[0]:
            chunk = os.read(fd, 4096)
            if not chunk:
                break
            self.buf += chunk
        while b"\n" in self.buf:
            raw, self.buf = self.buf.split(b"\n", 1)
            self.seen.append(raw.decode(errors="replace"))
        self.lines = []

    def stop(self, sig=signal.SIGTERM):
        """Sends `sig` (None: only waits for the end) and returns the status."""
        if sig is not None and self.proc.poll() is None:
            self.proc.send_signal(sig)
        _, err = self.proc.communicate(timeout=20)
        self.buf += err
        return self.proc.returncode


@unittest.skipUnless(os.access(APP, os.X_OK), f"{APP} not built")
class CheckLaunchTest(unittest.TestCase):
    def test_reports_ready_without_a_window(self):
        """As NBT Manager runs it after an install or an update: no display,
        ready on --ready-fd, heartbeats, then SIGTERM ends it with status 0."""
        with tempfile.TemporaryDirectory() as data:
            lease_fd = os.open(Path(data) / "lease", os.O_CREAT | os.O_RDWR, 0o600)
            rfd, wfd = os.pipe()
            env = {"NBT_LAUNCH": "check", "NBT_DATA_DIR": data}
            app = App(env, ["--ready-fd", str(wfd), "--lease-fd", str(lease_fd)], (wfd, lease_fd))
            os.close(wfd)
            try:
                app.wait(r"ready, 1280x480")
                for _ in range(2):  # ready, then a heartbeat
                    readable, _, _ = select.select([rfd], [], [], 5.0)
                    self.assertEqual(os.read(rfd, 1) if readable else b"", b"R")
                self.assertEqual(app.stop(), 0, app.seen[-20:])
            finally:
                if app.proc.poll() is None:
                    app.proc.kill()
                os.close(rfd)
                os.close(lease_fd)


@unittest.skipUnless(os.access(APP, os.X_OK), f"{APP} not built")
@unittest.skipUnless(shutil.which("Xvfb"), "Xvfb not installed")
class UserLaunchTest(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="nbt-aura-"))
        self.x, self.display = xvfb(self.tmp)
        self.controller_app, self.controller = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)

    def tearDown(self):
        self.controller_app.close()
        self.controller.close()
        self.x.terminate()
        self.x.wait(timeout=5)
        shutil.rmtree(self.tmp, ignore_errors=True)

    def start(self, theme=None, caps="show,controller", settings_file=None, extra=None, **settings):
        env = {
            "NBT_LAUNCH": "user", "DISPLAY": self.display, "LIBGL_ALWAYS_SOFTWARE": "1",
            "NBT_NO_AUDIO": "1", "NBT_DATA_DIR": str(self.tmp),
            "NBT_BRIDGE_CAPS": caps,
            "NBT_CONTROLLER_FD": str(self.controller_app.fileno()),
        }
        if settings_file:
            env["NBT_SETTINGS_FILE"] = str(settings_file)
        env.update({"NBT_SETTING_" + k.upper(): v for k, v in settings.items()})
        if theme:
            env["NBT_THEME"] = theme
        env.update(extra or {})
        app = App(env, pass_fds=(self.controller_app.fileno(),))
        self.addCleanup(lambda: app.proc.poll() is None and app.proc.kill())
        app.wait(rf"ready, 1280x480, caps {caps}")
        return app

    def test_it_runs_and_stops_when_asked(self):
        app = self.start(debug_log="on")
        time.sleep(0.5)
        self.assertIsNone(app.proc.poll())
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_the_welcome_gives_way_to_the_list_by_itself(self):
        app = self.start()
        app.wait(r"screen: welcome")
        app.wait(r"screen: list", timeout=6)
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_the_knob_goes_through_the_list_into_the_scene_and_back(self):
        app = self.start()
        app.wait(r"screen: welcome")
        knob = Knob(self.controller)
        knob.turn(1)  # any input ends the welcome, and chooses nothing yet
        app.wait(r"screen: list", timeout=3)
        knob.turn(2)
        knob.turn(-2)  # to the last card and back to the first
        knob.tap(PUSH)
        app.wait(r"screen: scene Spectrum", timeout=3)
        time.sleep(0.5)  # frames of the scene are drawn
        self.assertIsNone(app.proc.poll(), app.seen[-20:])
        knob.tap(BACK)
        app.wait(r"screen: list", timeout=3)
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_the_knob_opens_fireplace_and_goes_back(self):
        app = self.start()
        knob = Knob(self.controller)
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        app.wait(r"fireplace: frames loaded", timeout=5)  # after ready, a few each loop
        knob.turn(1)
        knob.tap(PUSH)
        app.wait(r"screen: scene Fireplace", timeout=3)
        app.wait(r"crackle: would play, no audio output", timeout=3)  # on by default; no device in tests
        time.sleep(0.5)
        self.assertIsNone(app.proc.poll(), app.seen[-20:])
        knob.tap(BACK)
        app.wait(r"screen: list", timeout=3)
        app.wait(r"crackle: would stop, no audio output", timeout=3)
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_the_knob_opens_waterfall_with_its_rush_and_goes_back(self):
        app = self.start()
        knob = Knob(self.controller)
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        app.wait(r"waterfall: frames loaded", timeout=8)  # a loading scene's refusal: navigator_test
        knob.turn(-1)  # before the first scene, the last
        knob.tap(PUSH)
        app.wait(r"screen: scene Waterfall", timeout=3)
        app.wait(r"rush: would play, no audio output", timeout=3)  # on by default; no device in tests
        time.sleep(0.5)  # frames of the scene are drawn
        self.assertIsNone(app.proc.poll(), app.seen[-20:])
        knob.tap(PUSH)  # sound control: the waterfall's own, not the fireplace's
        app.wait(r"rush: sound off", timeout=3)
        app.wait(r"rush: would stop, no audio output", timeout=3)
        knob.tap(BACK)
        app.wait(r"screen: list", timeout=3)
        knob.turn(-1)
        knob.tap(PUSH)
        app.wait(r"screen: scene Fireplace", timeout=3)
        app.wait(r"crackle: would play, no audio output", timeout=3)  # still on
        self.assertNotIn("late", "".join(app.seen))
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_the_back_arrow_in_the_scene_goes_back_to_the_list(self):
        app = self.start()
        knob = Knob(self.controller)
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        knob.tap(PUSH)
        app.wait(r"screen: scene Spectrum", timeout=3)
        knob.turn(-1)  # from the microphone to the arrow
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        self.assertNotIn("microphone: asked", "".join(app.seen))
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_a_push_in_the_scene_asks_for_the_microphone_that_is_not_there_yet(self):
        app = self.start()
        knob = Knob(self.controller)
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        knob.tap(PUSH)
        app.wait(r"screen: scene Spectrum", timeout=3)
        knob.tap(PUSH)  # with the panel shown, the push is on the microphone
        app.wait(r"microphone: asked on, unavailable", timeout=3)
        knob.tap(PUSH)
        app.wait(r"microphone: asked off, unavailable", timeout=3)
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_quick_turns_and_presses_reach_the_colour_control_in_order(self):
        app = self.start()
        knob = Knob(self.controller)
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        knob.tap(PUSH)
        app.wait(r"screen: scene Spectrum", timeout=3)
        # A controller can queue the whole gesture between two draws.
        knob.turn(1)
        for _ in range(2):  # open the strip, then its slider
            knob.send(PUSH)
            knob.send()
        knob.turn(-60)
        knob.send(PUSH)
        knob.send()
        app.wait(r"spectrum colour: manual #ff0000", timeout=3)
        self.assertEqual(app.stop(), 0)

    def test_spectrum_colour_commits_but_does_not_save_a_cancelled_preview(self):
        app = self.start()
        knob = Knob(self.controller)
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        knob.tap(PUSH)
        app.wait(r"screen: scene Spectrum", timeout=3)
        knob.turn(1)
        knob.tap(PUSH)
        knob.tap(PUSH)  # edit the hue
        knob.turn(-60)  # clamp to red; the default is 219 degrees
        knob.tap(PUSH)
        app.wait(r"spectrum colour: manual #ff0000", timeout=3)
        knob.tap(PUSH)
        knob.turn(24)  # preview green, still on screen when the app stops
        time.sleep(0.5)
        self.assertEqual(app.stop(), 0)
        # A new manager launch has its own controller, never queued releases
        # or sequence numbers from the previous session.
        self.controller.close()
        self.controller_app.close()
        self.controller_app, self.controller = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
        app = self.start()
        app.wait(r"spectrum colour: manual #ff0000", timeout=3)
        knob = Knob(self.controller)
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        knob.tap(PUSH)
        app.wait(r"screen: scene Spectrum", timeout=3)
        knob.turn(1)
        knob.tap(PUSH)
        knob.turn(1)  # Default blue
        knob.tap(PUSH)
        app.wait(r"spectrum colour: default #4d8cff", timeout=3)
        self.assertEqual(app.stop(), 0)
        app = self.start()
        app.wait(r"spectrum colour: default #4d8cff", timeout=3)
        self.assertEqual(app.stop(), 0)

    def test_a_push_in_fireplace_toggles_the_crackle(self):
        app = self.start()
        knob = Knob(self.controller)
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        app.wait(r"fireplace: frames loaded", timeout=5)  # opens only once they are up
        knob.turn(1)
        knob.tap(PUSH)
        app.wait(r"screen: scene Fireplace", timeout=3)
        app.wait(r"crackle: would play, no audio output", timeout=3)
        knob.tap(PUSH)  # sound control
        app.wait(r"crackle: sound off", timeout=3)
        app.wait(r"crackle: would stop, no audio output", timeout=3)
        knob.tap(PUSH)
        app.wait(r"crackle: sound on", timeout=3)
        app.wait(r"crackle: would play, no audio output", timeout=3)
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_the_theme_comes_from_the_cars_make(self):
        app = self.start()
        app.wait(r"theme bmw, microphone unavailable")
        self.assertEqual(app.stop(), 0, app.seen[-20:])
        app = self.start(theme="mini")
        app.wait(r"theme mini, ")
        self.assertEqual(app.stop(), 0, app.seen[-20:])
        app = self.start(theme="no-such-make")
        app.wait(r"theme bmw, ")
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_every_setting_of_the_package_is_one_the_app_takes(self):
        """release/package.args and the app name the same settings: each key,
        each of its choices, and the default for a value it does not list."""
        declared = package_settings()
        self.assertEqual(sorted(declared), ["debug_log", "frame_rate", "show_fps"])
        app = self.start()
        line = app.wait(r"settings: ")
        for key, (default, _) in declared.items():
            self.assertIn(f" {key}={default}", line)
        self.assertEqual(app.stop(), 0, app.seen[-20:])
        for key, (default, choices) in declared.items():
            for value, taken in [(c, c) for c in choices] + [("1000", default), ("", default)]:
                app = self.start(**{key: value})
                line = app.wait(r"settings: ")
                self.assertIn(f" {key}={taken}", line, f"{key}={value!r}")
                self.assertEqual(app.stop(), 0, app.seen[-20:])

    def frames(self, app):
        """The next once-a-second count of the debug log: (frames drawn
        because something moved, loops of the frame loop, frames put on screen
        whatever for)."""
        line = app.wait(r"frames in the last second: \d+ of \d+ loops, \d+ shown$", timeout=4)
        return tuple(int(n) for n in re.search(r"(\d+) of (\d+) loops, (\d+) shown$", line).groups())

    def test_a_moving_card_and_a_scene_draw_one_frame_each_loop(self):
        """What keeps the head unit cool: one frame per loop, no more, while
        something moves, on the list as in a scene. (Every card is a made
        scene's now and the chosen one always moves: the list has no rest.)
        The counter on screen changes nothing of it."""
        for show_fps in ("off", "on"):
            app = self.start(debug_log="on", show_fps=show_fps)
            knob = Knob(self.controller)
            knob.turn(1)
            app.wait(r"screen: list", timeout=3)
            time.sleep(3.0)  # the films' frames are up and the counter has its first value
            app.drain()  # from here on: the list, Spectrum's card moving
            self.frames(app)  # a second that may have begun before this moment
            for _ in range(2):
                moved, loops, shown = self.frames(app)
                self.assertGreater(loops, 5)
                self.assertLessEqual(loops, 32)
                self.assertEqual(moved, loops, f"show_fps={show_fps}")  # the card's frame each loop
                self.assertEqual(shown, loops, f"show_fps={show_fps}")  # and none besides
            knob.tap(PUSH)
            app.wait(r"screen: scene Spectrum", timeout=3)
            self.frames(app)  # the second the scene opened in
            for _ in range(2):
                moved, loops, shown = self.frames(app)
                self.assertEqual((moved, shown), (loops, loops), f"show_fps={show_fps}")  # a frame each loop
                self.assertLessEqual(loops, 32)  # 33 ms a loop: thirty or so, never a busy loop
            self.assertEqual(app.stop(), 0, app.seen[-20:])

    @unittest.skipUnless(sdk_has_cpu_frames(), "this SDK shows no window without OpenGL")
    def test_without_opengl_the_cpu_draws_the_gallery_and_every_scene(self):
        """The original NBT, whose GPU compiles no shader: the SDK's desktop
        stand-in has no GL context, and logs a sum of each frame's pixels."""
        def moving_frames():
            app.drain()
            return {app.wait(r"video: cpu frame \d+ 1280x480 sum ").split()[-1] for _ in range(8)}

        app = self.start(extra={"NBT_VIDEO_CPU": "1", "NBT_VIDEO_CPU_LOG": "1"})
        self.assertTrue(any("gl: none, the CPU draws" in line for line in app.seen), app.seen)
        knob = Knob(self.controller)
        knob.turn(1)
        app.wait(r"screen: list", timeout=3)
        for scene in ("Spectrum", "Fireplace", "Waterfall"):
            self.assertGreater(len(moving_frames()), 4, f"{scene}'s card")  # the chosen card plays
            knob.tap(PUSH)
            app.wait(rf"screen: scene {scene}", timeout=3)
            self.assertGreater(len(moving_frames()), 4, scene)
            knob.tap(BACK)
            app.wait(r"screen: list", timeout=3)
            knob.turn(1)
        self.assertFalse(any("withdrawn" in line for line in app.seen), app.seen[-20:])
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    @unittest.skipUnless(sdk_has_cpu_frames(), "this SDK shows no window without OpenGL")
    def test_the_cpus_picture_is_the_gpus(self):
        """Each screen drawn both ways, compared where nothing moves: the
        words and buttons, the ground, the cards' frames, the films at rest.
        A film that plays is compared by its mean colour."""
        knob = Knob(self.controller)  # one for both: its sequence only goes up

        def screens(cpu):
            seen = {}
            app = self.start(extra={"NBT_VIDEO_CPU": "1"} if cpu else {})
            time.sleep(0.5)
            seen["welcome"] = Screen(self.tmp)
            knob.send()  # where the knob stands, for an app just started
            knob.turn(1)
            app.wait(r"screen: list", timeout=3)
            if not cpu:
                app.wait(r"waterfall: frames loaded", timeout=8)  # the last to load
            time.sleep(1.0)  # the row is at rest
            seen["list"] = Screen(self.tmp)
            for scene in ("Spectrum", "Fireplace", "Waterfall"):
                knob.tap(PUSH)
                app.wait(rf"screen: scene {scene}", timeout=3)
                time.sleep(1.0)
                seen[scene] = Screen(self.tmp)
                knob.tap(BACK)
                app.wait(r"screen: list", timeout=3)
                knob.turn(1)
            self.assertEqual(app.stop(), 0, app.seen[-20:])
            return seen

        gpu, cpu = screens(cpu=False), screens(cpu=True)
        self.assertGreater(max(gpu["welcome"].part(0, 0, 1280, 480)), 200)  # its words are there
        still = {
            "welcome": [(0, 0, 1280, 480)],
            # All but the middle of the chosen card, where its bars play.
            "list": [(0, 0, 1280, 90), (0, 90, 480, 480), (800, 90, 1280, 480), (480, 290, 800, 480)],
            # Above the tallest bar, and beside the row of them.
            "Spectrum": [(0, 0, 1280, 76), (0, 76, 60, 480), (1220, 76, 1280, 480)],
        }
        for screen, boxes in still.items():
            for box in boxes:
                self.assertLessEqual(gpu[screen].furthest(cpu[screen], *box), 4, f"{screen} {box}")
        for film in ("Fireplace", "Waterfall"):
            for a, b in zip(gpu[film].mean(), cpu[film].mean()):
                self.assertLess(abs(a - b), 8, film)

    def test_a_frame_rate_chosen_while_running_takes_effect(self):
        """NBT Manager rewrites the settings while the app runs."""
        path = self.tmp / "settings"

        def write(**values):
            fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
            with open(fd, "w") as f:
                f.write("NBTVALUES1\n" + "".join(f"{k}={v}\n" for k, v in values.items()))

        write(frame_rate="30", debug_log="on")
        app = self.start(caps="show,controller,live-settings", settings_file=path)
        knob = Knob(self.controller)
        knob.tap(PUSH)
        app.wait(r"screen: list", timeout=3)
        knob.tap(PUSH)
        app.wait(r"screen: scene Spectrum", timeout=3)
        self.frames(app)
        _, at_thirty, _ = self.frames(app)
        write(frame_rate="60", debug_log="on")
        app.wait(r"settings changed: frame_rate=60 ", timeout=5)
        self.frames(app)  # the second it changed in
        moved, at_sixty, shown = self.frames(app)
        self.assertGreater(at_sixty, at_thirty + 8, (at_thirty, at_sixty))  # 16 ms a loop, not 33
        self.assertEqual((moved, shown), (at_sixty, at_sixty))
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_a_long_back_hold_quits(self):
        app = self.start()
        self.controller.send(controller_state(1))  # keys count once all were seen up
        self.controller.send(controller_state(2, BACK))
        app.wait(r"BACK held: closing", timeout=3)
        self.assertEqual(app.stop(None), 0, app.seen[-20:])


class PackageTest(unittest.TestCase):
    def test_the_package_declares_its_bridge_and_settings(self):
        """The Makefile's FORM, signed with a throw-away key: with the runner
        (module, guest) bridge 1.7 and `runner`; native, neither."""
        verify = MGR_DIR / "build" / "nbt-verify"
        if not (MGR_DIR / "tools/package.py").exists() or not verify.exists():
            self.skipTest("the manager's tools/package.py or build/nbt-verify is missing")
        if not shutil.which("openssl"):
            self.skipTest("openssl is missing")
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            key, public = tmp / "app.key", tmp / "app.pub"
            subprocess.run(["openssl", "genrsa", "-out", key, "3072"], check=True, capture_output=True)
            subprocess.run(["openssl", "rsa", "-in", key, "-pubout", "-out", public], check=True,
                           capture_output=True)
            # A stand-in for the payload: an ARM ELF header; with the runner it
            # carries the SDK's NBT ABI note, as the packer wants with `runner`.
            elf = bytearray(52)
            elf[:7] = b"\x7fELF\x01\x01\x01"
            if FORM == "native":
                elf[16:20] = b"\x02\x00\x28\x00"
                binary, payload = tmp / "stand-in", bytes(elf)
            else:
                note = struct.pack("<III", 4, 12, 1) + b"NBT\0" + struct.pack("<III", 1, 1, 1)
                struct.pack_into("<HHI", elf, 16, 3, 40, 1)
                struct.pack_into("<I", elf, 28, 52)
                struct.pack_into("<HHH", elf, 40, 52, 32, 1)
                phdr = struct.pack("<IIIIIIII", 4, 84, 0, 0, len(note), len(note), 4, 4)
                binary, payload = tmp / "stand-in.so", bytes(elf) + phdr + note
            binary.write_bytes(payload)
            subprocess.run(["make", "-s", "-C", str(ROOT), "package", f"FORM={FORM}", f"BUILD_DIR={tmp}",
                            f"PACKAGE_INPUT={binary}", f"APP_KEY={key}", f"NBT_MGR_DIR={MGR_DIR}",
                            f"NBT_SDK_DIR={SDK_DIR}", "APP_VERSION=0.1.0", "APP_SEQ=1000"],
                           check=True, capture_output=True)
            out = subprocess.run([str(verify), str(tmp / "aura-0.1.0.nbt"), str(public), "tg-aura",
                                  "nbt_6.5_armv7"], check=True, capture_output=True, text=True).stdout
            self.assertIn("app=tg-aura\n", out)
            if FORM == "native":
                self.assertIn("bridge=1.5\n", out)
                self.assertIn("bridge-uses=show,controller\n", out)
            else:
                self.assertIn("bridge=1.7\n", out)
                self.assertIn("bridge-uses=show,controller,runner\n", out)
            self.assertIn("bridge-optional=status,live-settings\n", out)


class NoticeTest(unittest.TestCase):
    def test_the_notices_are_current(self):
        if not (SDK_DIR / "tools/third_party_notices.py").exists():
            self.skipTest("no SDK checkout for its notices")
        check = subprocess.run([sys.executable, str(ROOT / "tools/make_notice.py"), "--check"],
                               env=dict(os.environ, NBT_SDK_DIR=str(SDK_DIR)),
                               capture_output=True, text=True)
        if check.returncode and "no picolibc notices" in check.stderr:
            self.skipTest("no NBT toolchain for its notices")
        self.assertEqual(check.returncode, 0, check.stderr)


if __name__ == "__main__":
    unittest.main()
