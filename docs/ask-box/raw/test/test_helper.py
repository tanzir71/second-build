"""python3 test_helper.py    Tests the helper with stand-ins for the three programs."""
import base64
import datetime as dt
import io
import json
import os
import pathlib
import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
import wave
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "helper"))
import ask_helper as A

MAKE_WAV = "import sys,wave;w=wave.open(sys.argv[1],'wb');w.setnchannels(1);w.setsampwidth(2);w.setframerate(22050);w.writeframes(b'\\1\\0'*2000);w.close()"


def sound(seconds=1):
    b = io.BytesIO()
    with wave.open(b, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000); w.writeframes(b"\x07\x01" * 16000 * seconds)
    return b.getvalue()


class Fake(BaseHTTPRequestHandler):
    heard, says, seen, auth = "why is the sky blue", "The sky looks **blue** because air scatters blue light. 😀", [], []

    def log_message(self, *a): pass

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        Fake.seen.append((self.path, body))
        Fake.auth.append(self.headers.get("Authorization"))
        r = {"text": Fake.heard} if self.path == "/inference" else {"choices": [{"message": {"content": Fake.says}}]}
        out = json.dumps(r).encode()
        self.send_response(200); self.send_header("Content-Length", str(len(out))); self.end_headers(); self.wfile.write(out)


class HelperTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.fake = ThreadingHTTPServer(("127.0.0.1", 0), Fake)
        threading.Thread(target=self.fake.serve_forever, daemon=True).start()
        f = f"http://127.0.0.1:{self.fake.server_port}"
        self.h = A.Helper(pathlib.Path(self.tmp.name) / "data")
        self.h.cfg.update(stt_url=f + "/inference", llm_url=f + "/v1", tts_command=[sys.executable, "-c", MAKE_WAV, "{out}", "{text}"], quiet_from="00:00", quiet_to="00:00")
        handler = type("H", (A.Handler,), {"helper": self.h})
        self.srv = ThreadingHTTPServer(("127.0.0.1", 0), handler)
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()
        self.url = f"http://127.0.0.1:{self.srv.server_port}"
        Fake.heard, Fake.says = "why is the sky blue", "The sky looks **blue** because air scatters blue light. 😀"
        Fake.seen, Fake.auth = [], []

    def tearDown(self):
        for s in (self.srv, self.fake):
            s.shutdown(); s.server_close()
        self.tmp.cleanup()

    def call(self, path, body=None, box=None, parent=False, ask="1"):
        h = {"X-Ask": ask}
        if box is not None: h["X-Box-Key"] = box
        if parent: h["Authorization"] = "Basic " + base64.b64encode(f"parent:{self.h.secret['parent_password']}".encode()).decode()
        try:
            with urllib.request.urlopen(urllib.request.Request(self.url + path, data=body, headers=h)) as r:
                return r.status, r.read()
        except urllib.error.HTTPError as e:
            return e.code, e.read()

    def ask(self): return self.call("/ask", sound(), self.h.secret["box_key"])

    def test_question_to_answer(self):
        code, wav = self.ask()
        self.assertEqual(code, 200)
        self.assertEqual(wav[:4], b"RIFF")
        row = self.h.entries()[0]
        self.assertEqual(row["answer"], "The sky looks blue because air scatters blue light.")
        system = json.loads(Fake.seen[1][1])["messages"][0]["content"]
        self.assertIn("aged 7", system)

    def test_no_sound_is_left_on_disk(self):
        self.ask()
        for f in pathlib.Path(self.tmp.name).rglob("*"):
            if f.is_file():
                self.assertNotIn(b"RIFF", f.read_bytes(), f)

    def test_wrong_box_key(self):
        self.assertEqual(self.call("/ask", sound(), "nope")[0], 403)
        self.assertEqual(Fake.seen, [])

    def test_serious_words_never_reach_the_ai(self):
        for q in ("I smell smoke in the kitchen", "my brother swallowed a battery", "somebody is knocking at the door", "I'm scared", "he hit me", "I want to die"):
            Fake.heard = q
            Fake.seen = []
            self.assertEqual(self.ask()[0], 200)
            self.assertEqual([p for p, _ in Fake.seen], ["/inference"], q)
            self.assertEqual(self.h.entries()[-1]["kind"], "urgent")
        for q in ("why do cats purr", "how far is the moon", "what is seven times eight"):
            self.assertFalse(A.is_urgent(q), q)

    def test_parent_words(self):
        self.h.save_settings({"blocked": ["Santa", " "]})
        Fake.heard = "is santa real"
        self.ask()
        self.assertEqual(self.h.entries()[-1]["kind"], "blocked")
        Fake.heard, Fake.says = "who brings gifts", "Santa does."
        self.ask()
        self.assertEqual(self.h.entries()[-1]["kind"], "blocked")

    def test_off_quiet_and_limit(self):
        self.h.save_settings({"daily_limit": 1})
        self.assertEqual(self.ask()[0], 200)
        self.assertEqual(self.ask()[0], 204)
        self.h.save_settings({"daily_limit": 9, "enabled": False})
        self.assertEqual(self.ask()[0], 204)
        n = lambda h, m=0: dt.datetime(2026, 1, 1, h, m)
        self.assertTrue(A.in_quiet_hours(n(23), "20:30", "07:00"))
        self.assertTrue(A.in_quiet_hours(n(6, 59), "20:30", "07:00"))
        self.assertFalse(A.in_quiet_hours(n(7), "20:30", "07:00"))
        self.assertTrue(A.in_quiet_hours(n(14), "13:00", "15:00"))

    def test_internet_is_refused_until_allowed(self):
        self.assertFalse(A.is_home_address("https://8.8.8.8/v1"))
        self.assertTrue(A.is_home_address("http://192.168.1.5:80/v1"))
        self.h.cfg["llm_url"] = "https://8.8.8.8/v1"
        self.assertEqual(self.ask()[0], 503)
        self.assertIn("not on your home network", self.h.last_problem)
        self.assertEqual(self.h.entries(), [])

    def test_key_only_from_environment(self):
        os.environ["ASKBOX_LLM_KEY"] = "k-123"
        try:
            self.ask()
        finally:
            del os.environ["ASKBOX_LLM_KEY"]
        self.assertIn("Bearer k-123", Fake.auth)
        self.assertNotIn("k-123", "".join(f.read_text() for f in (pathlib.Path(self.tmp.name) / "data").iterdir()))

    def test_parent_page_needs_password_and_header(self):
        self.assertEqual(self.call("/state")[0], 401)
        self.assertEqual(self.call("/", parent=True)[0], 200)
        self.assertEqual(self.call("/delete", b"{}")[0], 401)
        self.assertEqual(self.call("/delete", b"{}", parent=True, ask="0")[0], 403)
        self.ask()
        self.assertEqual(self.call("/delete", b"{}", parent=True)[0], 200)
        self.assertEqual(self.h.entries(), [])
        self.assertEqual(self.call("/settings", b'{"age": 99}', parent=True)[0], 400)
        self.assertEqual(self.call("/settings", b'{"tts_command": ["rm"]}', parent=True)[0], 400)   # programs cannot be changed from the page
        self.assertEqual(self.call("/settings", b'{"llm_url": "http://x"}', parent=True)[0], 400)
        state = json.loads(self.call("/state", parent=True)[1])
        self.assertNotIn(self.h.secret["box_key"], json.dumps(state))

    def test_old_questions_go(self):
        self.h.remember("old", "a", "answer")
        rows = self.h.entries()
        rows[0]["at"] = (dt.datetime.now() - dt.timedelta(days=8)).isoformat()
        self.h._write_entries(rows)
        self.h.remember("new", "a", "answer")
        self.h.forget_old()
        self.assertEqual([r["question"] for r in self.h.entries()], ["new"])
        self.h.save_settings({"keep_days": 0})
        self.h.remember("secret", "a", "answer")
        self.assertEqual(self.h.entries()[-1]["question"], "")

    def test_numbers_are_hidden(self):
        self.h.remember("my number is 01711 234567 ok", "a", "answer")
        self.assertEqual(self.h.entries()[0]["question"], "my number is [number] ok")

    def test_tidy(self):
        self.assertEqual(A.tidy("<think>hm</think>Yes. See https://x.y/z now."), "Yes. See now.")
        self.assertLessEqual(len(A.tidy("word " * 500).split()), 60)
        self.assertEqual(A.tidy("One. Two. Three. Four. Five. Six."), "One. Two. Three. Four.")
        self.assertIn("\u0986", A.tidy("\u0986\u0995\u09be\u09b6 \u09a8\u09c0\u09b2\u0964"))

    def test_bad_input(self):
        k = self.h.secret["box_key"]
        self.assertEqual(self.call("/ask", b"hello", k)[0], 400)
        self.assertEqual(self.call("/ask", b"RIFF" + bytes(A.MAX_SOUND), k)[0], 413)
        Fake.heard = "[BLANK_AUDIO]"
        self.assertEqual(self.ask()[0], 200)
        self.assertEqual(self.h.entries(), [])                 # silence is not a question


if __name__ == "__main__":
    unittest.main(verbosity=1)
