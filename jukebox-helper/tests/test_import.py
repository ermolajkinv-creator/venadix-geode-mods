import http.client
import json
from pathlib import Path
import sys
import tempfile
import threading
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "resources"))
import nong


class ImportTests(unittest.TestCase):
    def test_share_links(self):
        watch = "https://www.youtube.com/watch?v=jNQXAC9IVRw"
        for link in (watch, " https://youtu.be/jNQXAC9IVRw?si=x ",
                     "m.youtube.com/watch?list=foo&v=jNQXAC9IVRw", "https://youtube.com/shorts/jNQXAC9IVRw",
                     "https://youtube.com/live/jNQXAC9IVRw?t=5", "https://youtube.com/embed/jNQXAC9IVRw"):
            self.assertEqual(nong.video_url(link), watch)
        url = "https://www.tiktok.com/@friend/video/7422222222222222222"
        self.assertEqual(nong.video_url(url + "?lang=en"), url)
        for base in ("https://vm.tiktok.com/", "https://vt.tiktok.com/", "https://www.tiktok.com/t/"):
            self.assertEqual(nong.video_url(base + "Z123abc/?a=b"), base + "Z123abc/")
        for invalid in (None, "https://youtube.com.example.org/watch?v=jNQXAC9IVRw",
                        "https://youtube.com@other.example/shorts/jNQXAC9IVRw",
                        "https://www.youtube.com/playlist?list=a", "file:///sdcard/video",
                        "https://vm.tiktok.com/../../a", "https://youtube.com/watch?v=a&v=b"):
            with self.assertRaises(ValueError):
                nong.video_url(invalid)

    def test_local_import(self):
        calls = []
        audio = b"ID3" + bytes(range(255))
        def convert(url, stage):
            calls.append(url)
            (stage / "track.mp3").write_bytes(audio)
            (stage / "source.mp4").write_bytes(b"do not retain the video")
            return {"title": "Test", "artist": "Artist"}
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            key = "a" * 32
            server = nong.ThreadingHTTPServer(("127.0.0.1", 0), nong.Handler)
            server.library = nong.Library(root, key, convert)
            worker = threading.Thread(target=server.serve_forever, daemon=True)
            worker.start()
            try:
                def request(path, body=None, token=key, extra=None):
                    conn = http.client.HTTPConnection(*server.server_address, timeout=3)
                    headers = {"Authorization": "Bearer " + token, "Content-Type": "application/json"}
                    headers.update(extra or {})
                    conn.request("GET" if body is None else "POST", path,
                                 json.dumps({"url": body}) if body is not None else None, headers)
                    response = conn.getresponse()
                    result = (response.status, response.read(), response.getheader("Content-Type"))
                    conn.close()
                    return result
                link = "https://youtu.be/jNQXAC9IVRw"
                self.assertEqual(request("/convert", link, token="wrong")[0], 403)
                self.assertEqual(request("/convert", link, extra={"Origin": "https://example.com"})[0], 404)
                self.assertEqual(request("/convert", "invalid")[0], 400)
                self.assertEqual(calls, [])
                status, data, _ = request("/convert", link)
                self.assertEqual(status, 200)
                result = json.loads(data)
                self.assertEqual(result["artist"], "Artist")
                self.assertRegex(result["id"], "^[a-f0-9]{32}$")
                route = "/audio/" + result["id"] + ".mp3"
                self.assertEqual(request(route), (200, audio, "audio/mpeg"))
                self.assertEqual(request("/audio/" + "0"*32 + ".mp3")[0], 404)
                self.assertEqual(request("/audio/../pair")[0], 404)
                server.library = nong.Library(root, key, convert)
                self.assertEqual(request("/convert", "https://youtube.com/shorts/jNQXAC9IVRw")[1], data)
                self.assertEqual(len(calls), 1)
                self.assertEqual({p.name for p in (root / result["id"]).iterdir()}, {"info.json", "track.mp3"})
            finally:
                server.shutdown()
                server.server_close()
                worker.join()

    def test_failed_import_can_retry(self):
        def fail(url, stage):
            (stage / "partial").write_bytes(b"a")
            raise nong.ImportErrorMessage("unavailable")
        with tempfile.TemporaryDirectory() as temp:
            lib = nong.Library(Path(temp), "k", fail)
            for attempt in range(2):
                with self.assertRaisesRegex(nong.ImportErrorMessage, "unavailable"):
                    lib.prepare("https://youtu.be/jNQXAC9IVRw")
                self.assertEqual(list(Path(temp).iterdir()), [])
            with lib.lock, self.assertRaisesRegex(nong.ImportErrorMessage, "Another"):
                lib.prepare("https://youtu.be/jNQXAC9IVRw")


if __name__ == "__main__":
    unittest.main()
