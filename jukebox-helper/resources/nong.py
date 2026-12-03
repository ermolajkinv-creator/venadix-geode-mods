"""On-device converter for the Venadix Jukebox Helper (Linux and Termux)."""

import hashlib
import hmac
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit

PORT = 38743
AUDIO_LIMIT = 64 * 1024 * 1024
ROOT = Path(__file__).resolve().parent
YOUTUBE = {"youtube.com", "www.youtube.com", "m.youtube.com", "music.youtube.com"}
TIKTOK = {"tiktok.com", "www.tiktok.com", "m.tiktok.com"}


class ImportErrorMessage(Exception):
    pass


def video_url(text):
    """Only single videos. Drop playlist, time and share-tracking parameters."""
    if not isinstance(text, str) or len(text) > 2048:
        raise ValueError
    text = text.strip()
    if not text or any(c.isspace() or ord(c) < 32 for c in text):
        raise ValueError
    parts = urlsplit(text if "://" in text else "https://" + text)
    host = parts.netloc.lower()
    if parts.scheme not in ("https", "http"):
        raise ValueError
    path = parts.path.rstrip("/")
    if host in YOUTUBE or host == "youtu.be":
        if host == "youtu.be":
            identifier = path[1:]
        elif path == "/watch":
            ids = parse_qs(parts.query).get("v", [])
            identifier = ids[0] if len(ids) == 1 else ""
        elif path.startswith(("/shorts/", "/live/", "/embed/")):
            identifier = path.split("/", 2)[2]
        else:
            raise ValueError
        if re.fullmatch(r"[a-zA-Z0-9_-]{11}", identifier):
            return "https://www.youtube.com/watch?v=" + identifier
    if host in TIKTOK:
        if re.fullmatch(r"/@[A-Za-z0-9._-]+/video/[0-9]{8,22}", path):
            return "https://www.tiktok.com" + path
        if re.fullmatch(r"/t/[A-Za-z0-9_-]+", path):
            return "https://www.tiktok.com" + path + "/"
    if host in {"vm.tiktok.com", "vt.tiktok.com"} and re.fullmatch(r"/[A-Za-z0-9_-]+", path):
        return "https://" + host + path + "/"
    raise ValueError


def extract(url, staging):
    executable = shutil.which("yt-dlp")
    command = [executable] if executable else [sys.executable, "-m", "yt_dlp"]
    args = command + ["--ignore-config", "--no-playlist",
            "--use-extractors", "youtube,tiktok,vm[.]tiktok", "--js-runtimes", "node",
            "--no-progress", "--no-warnings", "--no-simulate", "--socket-timeout", "25",
            "--max-filesize", "192M", "--match-filter", "!is_live & duration <=? 2700",
            "-f", "bestaudio/best", "-x", "--audio-format", "mp3", "--audio-quality", "160K",
            "--write-info-json", "-o", str(staging / "track.%(ext)s"), "--", url]
    proc = subprocess.Popen(args, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                            start_new_session=True)
    try:
        _, errors = proc.communicate(timeout=600)
    except subprocess.TimeoutExpired:
        os.killpg(proc.pid, signal.SIGKILL)
        proc.communicate()
        raise ImportErrorMessage("Conversion timed out. Try a shorter video.") from None
    if proc.returncode:
        message = errors.decode(errors="replace").lower()
        if any(s in message for s in ("private", "unavailable", "not available",
                                       "sign in", "login", "not a bot", "not found", "age-restricted", "blocked", "403 forbidden")):
            raise ImportErrorMessage("The video service denied access to this video.")
        if "ffmpeg" in message and "not found" in message:
            raise ImportErrorMessage("FFmpeg is missing. Run Setup again.")
        raise ImportErrorMessage("Could not fetch the audio. Update with Setup or try another video.")
    audio = staging / "track.mp3"
    if not audio.is_file() or not 0 < audio.stat().st_size <= AUDIO_LIMIT:
        raise ImportErrorMessage("No usable MP3. Choose a non-live video under 45 minutes.")
    raw = json.loads((staging / "track.info.json").read_text())
    return {"title": str(raw.get("track") or raw.get("title") or "Video")[:160],
            "artist": str(raw.get("artist") or raw.get("uploader") or raw.get("channel") or "Unknown")[:160]}


class Library:
    def __init__(self, directory, key, converter=extract):
        self.directory = directory
        self.key = key
        self.convert = converter
        self.lock = threading.Lock()
        self.directory.mkdir(parents=True, exist_ok=True)

    def prepare(self, url):
        uid = hmac.new(self.key.encode(), url.encode(), hashlib.sha256).hexdigest()[:32]
        final = self.directory / uid
        if not self.lock.acquire(blocking=False):
            raise ImportErrorMessage("Another video is converting. Try again when it finishes.")
        try:
            if not final.exists():
                with tempfile.TemporaryDirectory(dir=self.directory) as temp:
                    stage = Path(temp)
                    metadata = self.convert(url, stage)
                    # Publish the metadata and MP3 together, excluding source video and extractor data.
                    ready = stage / "ready"
                    ready.mkdir()
                    (stage / "track.mp3").rename(ready / "track.mp3")
                    (ready / "info.json").write_text(json.dumps(metadata), encoding="utf-8")
                    ready.rename(final)
            return dict(json.loads((final / "info.json").read_text(encoding="utf-8")), id=uid)
        finally:
            self.lock.release()


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass  # Audio URLs are local access tokens.

    def reply(self, status, body):
        data = json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def local_request(self):
        return (self.headers.get("Host") == "127.0.0.1:" + str(self.server.server_port)
                and not self.headers.get("Origin"))

    def do_POST(self):
        if self.path != "/convert" or not self.local_request():
            return self.reply(404, {})
        if not hmac.compare_digest(self.headers.get("Authorization", "").encode(),
                                   ("Bearer " + self.server.library.key).encode()):
            return self.reply(403, {"error": "Run Setup again to pair this device."})
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 0 < size <= 12288 or self.headers.get_content_type() != "application/json":
                raise ValueError
            url = video_url(json.loads(self.rfile.read(size))["url"])
        except (ValueError, KeyError, TypeError):
            return self.reply(400, {"error": "Paste a link to a YouTube video, Short or TikTok."})
        try:
            result = self.server.library.prepare(url)
        except ImportErrorMessage as exc:
            return self.reply(422, {"error": str(exc)})
        except (OSError, ValueError):
            return self.reply(500, {"error": "Conversion could not finish. Check free storage and rerun Setup."})
        self.reply(200, result)

    def do_GET(self):
        match = re.fullmatch(r"/audio/([0-9a-f]{32})\.mp3", self.path)
        if not match or not self.local_request():
            return self.reply(404, {})
        try:
            audio = (self.server.library.directory / match[1] / "track.mp3").open("rb")
        except FileNotFoundError:
            return self.reply(404, {"error": "Import this video again."})
        with audio:
            self.send_response(200)
            self.send_header("Content-Type", "audio/mpeg")
            self.send_header("Content-Length", str(os.fstat(audio.fileno()).st_size))
            self.end_headers()
            shutil.copyfileobj(audio, self.wfile)


if __name__ == "__main__":
    key = (ROOT / "pair").read_text().strip()
    if not re.fullmatch("[a-f0-9]{32}", key):
        sys.exit("Open Setup in Jukebox Helper to pair this device.")
    try:
        server = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    except OSError as exc:
        sys.exit(f"Cannot start the local converter: {exc}. Stop the old session with Ctrl+C and retry.")
    server.library = Library(ROOT / "audio", key)
    print("NONG converter ready. Keep this terminal open and return to Geometry Dash.", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
