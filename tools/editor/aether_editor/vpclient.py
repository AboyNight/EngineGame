"""Client for the persistent aether_viewport process (JSON lines protocol).

Fully synchronous: one request -> one reply. Frames are header line + raw RGB.
"""
import json
import os
import select
import shutil
import subprocess
import time


def find_engine_bin(name):
    """Locate an engine binary: AETHER_BIN env, <repo>/build, or PATH."""
    env = os.environ.get("AETHER_BIN")
    if env:
        cand = os.path.join(env, name)
        if os.path.isfile(cand):
            return cand
    here = os.path.dirname(os.path.abspath(__file__))
    root = here
    for _ in range(5):
        cand = os.path.join(root, "build", name)
        if os.path.isfile(cand) and os.access(cand, os.X_OK):
            return cand
        cand = os.path.join(root, name)
        if os.path.isfile(cand) and os.access(cand, os.X_OK):
            return cand
        root = os.path.dirname(root)
    return shutil.which(name)


class ViewportClient:
    def __init__(self, project_root):
        self.project_root = project_root
        self.proc = None
        self.ok = False
        self.error = None
        self._rest = b""
        self.start()

    def start(self):
        exe = find_engine_bin("aether_viewport")
        if not exe:
            self.error = ("aether_viewport introuvable. Compilez le moteur "
                          "(cmake --build build) ou definissez AETHER_BIN.")
            return
        try:
            self.proc = subprocess.Popen(
                [exe, self.project_root],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=subprocess.DEVNULL, bufsize=0)
            self.ok = True
        except OSError as exc:
            self.error = str(exc)

    def alive(self):
        return self.proc is not None and self.proc.poll() is None

    def _readline(self, timeout):
        buf = bytearray(self._rest)
        self._rest = b""
        t0 = time.time()
        p = select.poll()
        p.register(self.proc.stdout, select.POLLIN)
        while True:
            idx = buf.find(b"\n")
            if idx >= 0:
                line = bytes(buf[:idx])
                self._rest = bytes(buf[idx + 1:])
                return line
            remaining = timeout - (time.time() - t0)
            if remaining <= 0:
                return None
            if not p.poll(int(remaining * 1000)):
                return None
            out = self.proc.stdout
            chunk = out.read1(65536) if hasattr(out, "read1") else os.read(out.fileno(), 65536)
            if not chunk:
                self.ok = False
                return None
            buf.extend(chunk)

    def _read_exact(self, n, timeout):
        buf = bytearray(self._rest)
        self._rest = b""
        t0 = time.time()
        p = select.poll()
        p.register(self.proc.stdout, select.POLLIN)
        while len(buf) < n:
            remaining = timeout - (time.time() - t0)
            if remaining <= 0:
                return None
            if not p.poll(int(remaining * 1000)):
                return None
            out = self.proc.stdout
            chunk = out.read1(n - len(buf)) if hasattr(out, "read1") else os.read(out.fileno(), n - len(buf))
            if not chunk:
                self.ok = False
                return None
            buf.extend(chunk)
        return bytes(buf)

    def call(self, cmd, timeout=15.0, **fields):
        if not self.alive():
            return {"ok": False, "error": "viewport process dead"}
        msg = dict(fields)
        msg["cmd"] = cmd
        try:
            self.proc.stdin.write((json.dumps(msg) + "\n").encode())
            self.proc.stdin.flush()
        except (OSError, ValueError):
            self.ok = False
            return {"ok": False, "error": "viewport stdin closed"}
        line = self._readline(timeout)
        if line is None:
            return {"ok": False, "error": "viewport timeout on '" + cmd + "'"}
        try:
            return json.loads(line.decode("utf-8", "replace"))
        except ValueError:
            return {"ok": False, "error": "bad reply"}

    def frame(self, timeout=15.0):
        if not self.alive():
            return None
        try:
            self.proc.stdin.write(b'{"cmd":"frame"}\n')
            self.proc.stdin.flush()
        except OSError:
            self.ok = False
            return None
        line = self._readline(timeout)
        if line is None:
            return None
        try:
            hdr = json.loads(line.decode("utf-8", "replace"))
        except ValueError:
            return None
        w, h = int(hdr["w"]), int(hdr["h"])
        need = w * h * 3
        if need <= 0:
            return None
        rgb = self._read_exact(need, timeout)
        if rgb is None:
            return None
        return {"w": w, "h": h, "rgb": rgb}

    def close(self):
        if self.alive():
            try:
                self.proc.stdin.write(b'{"cmd":"quit"}\n')
                self.proc.stdin.flush()
                self.proc.wait(timeout=3)
            except (OSError, subprocess.TimeoutExpired):
                self.proc.kill()
