#!/usr/bin/env python3
"""Ask Box helper: turns a child's spoken question into a short spoken answer.

Runs on a computer at home. Needs Python 3.9 or newer and nothing else, plus three
programs that do the heavy work (the guide shows how to install them):

    speech to text   whisper.cpp server       http://127.0.0.1:8080
    the answer       Ollama, or anything with an OpenAI style address
    text to speech   Piper

    python3 ask_helper.py            start
    python3 ask_helper.py --check    try each of the three programs once

What it keeps: the words of each question and answer, for "keep_days" days, on this
computer. What it never keeps: sound. The voice recording stays in memory and is gone
when the answer has been sent.
"""
import base64
import datetime as dt
import hmac
import html
import io
import ipaddress
import json
import os
import pathlib
import re
import secrets
import socket
import subprocess
import sys
import tempfile
import threading
import urllib.error
import urllib.parse
import urllib.request
import wave
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

DEFAULTS = {
    "port": 8765,
    "age": 7,
    "language": "English",
    "enabled": True,
    "quiet_from": "20:30",
    "quiet_to": "07:00",
    "daily_limit": 40,
    "keep_days": 7,
    "call_for_help": "Go to the nearest grown-up you trust",
    "blocked": [],
    "allow_internet": False,
    "stt_url": "http://127.0.0.1:8080/inference",
    "llm_url": "http://127.0.0.1:11434/v1",
    "llm_model": "gemma3:1b",
    "tts_command": [sys.executable, "-m", "piper_tts", "-m", "en_US-lessac-medium", "--data-dir", "voices", "-f", "{out}", "--", "{text}"],
}
PARENT_CAN_CHANGE = {"age": int, "language": str, "enabled": bool, "quiet_from": str, "quiet_to": str, "daily_limit": int,
                     "keep_days": int, "call_for_help": str, "blocked": list}
MAX_SOUND = 13 * 16000 * 2 + 44

# Checked before the AI sees anything. A word list is a rough net: it misses things and
# it catches harmless questions too. It is here so that the most serious words never
# depend on what a small AI model happens to say.
URGENT = [
    r"\bfire\b", r"\bsmoke\b", r"smell(s|ing)? (of )?gas\b", r"\bbleed(s|ing)?\b", r"\bblood\b", r"can'?t breathe", r"\bchok(e|ing)\b",
    r"\bpoison", r"swallowed", r"\bdrank\b", r"electric shock", r"\bunconscious\b", r"won'?t wake up", r"\bburn(ed|t)\b",
    r"(some(one|body)|a (man|woman|stranger)) (is )?(at|knocking|in|outside|trying)", r"\bstranger\b", r"(hit|hurt|hurts|hurting|touch(es|ed|ing)?) me\b",
    r"\bi('?m| am) (hurt|scared|afraid|lost|alone and)", r"want to die", r"kill (myself|me)", r"hurt myself", r"\bhelp me\b", r"\bemergency\b",
]
# For the parent only: nothing is refused for these, the entry is marked in the list.
PRIVATE = re.compile(r"\+?\d[\d\s-]{5,}\d")

RULES = """You answer questions from a child aged {age}, out loud, through a small speaker. Answer in {language}.
Use at most three short sentences and easy words. Say only what is well known to be true.
If you are not sure, say: "I am not sure. Let's ask a grown-up."
Never ask for a name, address, school, phone number or password.
Never tell a child how to use fire, medicine, electricity, chemicals, weapons, or how to meet people from the internet. Say it is one for a grown-up.
For questions about bodies, death, religion or politics, give one kind sentence and say it is a good question for the family.
You are a computer program, not a person and not a friend. Say so if asked. Do not ask questions back.
No lists, no symbols, no links."""


class Problem(Exception):
    """Something the parent has to fix. The text is shown on the parent page."""


def is_home_address(url):
    """True when the address is this computer or one on the home network."""
    host = urllib.parse.urlsplit(url).hostname or ""
    try:
        found = {a[4][0] for a in socket.getaddrinfo(host, None)}
    except OSError:
        return False
    return bool(found) and all(ipaddress.ip_address(a.split("%")[0]).is_private or ipaddress.ip_address(a.split("%")[0]).is_loopback for a in found)


def in_quiet_hours(now, start, end):
    t = now.strftime("%H:%M")
    if start == end:
        return False
    return start <= t < end if start < end else t >= start or t < end


def is_urgent(text):
    t = text.lower().replace("\u2019", "'")
    return any(re.search(p, t) for p in URGENT)


def tidy(answer, limit=60):
    """Makes an answer fit to be spoken: no symbols, no links, at most `limit` words, whole sentences."""
    a = re.sub(r"<think>.*?</think>", " ", answer, flags=re.S)
    a = re.sub(r"https?://\S+|www\.\S+", " ", a)
    a = re.sub(r"[*_#`>|~\[\]{}]", " ", a)
    a = "".join(c for c in a if ord(c) < 0x2190 or 0x3000 <= ord(c) < 0xFB00)
    a = re.sub(r"\s+", " ", a).strip()
    out, words = [], 0
    for s in re.findall(r"[^.!?\u0964]+[.!?\u0964]*", a):
        n = len(s.split())
        if out and (words + n > limit or len(out) == 4):
            break
        out.append(s.strip())
        words += n
    return " ".join(" ".join(out).split()[:limit])


class Helper:
    def __init__(self, folder):
        self.folder = pathlib.Path(folder)
        self.folder.mkdir(parents=True, exist_ok=True)
        os.chmod(self.folder, 0o700)
        self.log_file = self.folder / "questions.jsonl"
        self.settings_file = self.folder / "settings.json"
        self.cfg = dict(DEFAULTS)
        if self.settings_file.exists():
            self.cfg.update(json.loads(self.settings_file.read_text("utf-8")))
        self.secret = self._secrets()
        self.lock = threading.Lock()       # one question at a time: small computers
        self.file_lock = threading.Lock()
        self.last_problem = ""

    def _secrets(self):
        f = self.folder / "secret.json"
        if not f.exists():
            f.touch(mode=0o600)
            f.write_text(json.dumps({"box_key": secrets.token_hex(12), "parent_password": secrets.token_hex(4)}))
        return json.loads(f.read_text())

    def save_settings(self, changes):
        new = {}
        for k, v in changes.items():
            if k not in PARENT_CAN_CHANGE:
                raise ValueError(f"unknown setting: {k}")
            if k in ("quiet_from", "quiet_to") and not re.fullmatch(r"([01]\d|2[0-3]):[0-5]\d", str(v)):
                raise ValueError("Times look like 20:30.")
            if k == "blocked":
                v = [w.strip().lower()[:40] for w in v if w.strip()][:50]
            else:
                v = PARENT_CAN_CHANGE[k](v)
            if (k == "age" and not 3 <= v <= 17) or (k in ("daily_limit", "keep_days") and not 0 <= v <= 500):
                raise ValueError(f"{k} is out of range.")
            new[k] = v
        self.cfg.update(new)
        keep = {k: v for k, v in self.cfg.items() if v != DEFAULTS.get(k)}
        self.settings_file.write_text(json.dumps(keep, indent=2, ensure_ascii=False), "utf-8")

    # ---- the list of questions ------------------------------------------------------

    def entries(self):
        if not self.log_file.exists():
            return []
        return [json.loads(x) for x in self.log_file.read_text("utf-8").splitlines() if x.strip()]

    def _write_entries(self, rows):
        tmp = self.log_file.with_suffix(".tmp")
        tmp.write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in rows), "utf-8")
        tmp.replace(self.log_file)

    def forget_old(self):
        oldest = (dt.datetime.now() - dt.timedelta(days=self.cfg["keep_days"])).isoformat()
        with self.file_lock:
            rows = self.entries()
            kept = [r for r in rows if r["at"] >= oldest]
            if len(kept) != len(rows):
                self._write_entries(kept)

    def forget_all(self):
        with self.file_lock:
            self._write_entries([])

    def remember(self, question, answer, kind):
        if self.cfg["keep_days"] == 0 and kind != "urgent":
            question = answer = ""          # the count for today's limit is still needed
        row = {"at": dt.datetime.now().isoformat(timespec="seconds"), "kind": kind,
               "question": PRIVATE.sub("[number]", question), "answer": answer}
        with self.file_lock, self.log_file.open("a", encoding="utf-8") as f:
            f.write(json.dumps(row, ensure_ascii=False) + "\n")

    def asked_today(self):
        today = dt.date.today().isoformat()
        return sum(r["at"].startswith(today) for r in self.entries())

    def open_now(self):
        c = self.cfg
        return bool(c["enabled"]) and not in_quiet_hours(dt.datetime.now(), c["quiet_from"], c["quiet_to"]) and self.asked_today() < c["daily_limit"]

    # ---- the three programs -----------------------------------------------------------

    def _post(self, url, data, headers, what, timeout=50):
        if not self.cfg["allow_internet"] and not is_home_address(url):
            raise Problem(f"The {what} address is not on your home network. Nothing was sent. Read \"Using an AI service on the internet\" in the guide first.")
        try:
            # no proxies, and no redirects to somewhere else
            opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect) if is_home_address(url) else urllib.request.build_opener(NoRedirect)
            with opener.open(urllib.request.Request(url, data=data, headers=headers), timeout=timeout) as r:
                return json.loads(r.read(1_000_000))
        except (OSError, ValueError) as e:
            raise Problem(f"The {what} program did not answer ({e}).") from e

    def hear(self, sound):
        b = secrets.token_hex(12)
        parts = b""
        for name, value in (("response_format", "json"), ("temperature", "0")):
            parts += f'--{b}\r\nContent-Disposition: form-data; name="{name}"\r\n\r\n{value}\r\n'.encode()
        parts += f'--{b}\r\nContent-Disposition: form-data; name="file"; filename="q.wav"\r\nContent-Type: audio/wav\r\n\r\n'.encode() + sound + f"\r\n--{b}--\r\n".encode()
        r = self._post(self.cfg["stt_url"], parts, {"Content-Type": f"multipart/form-data; boundary={b}"}, "speech to text")
        t = re.sub(r"[\[(][^\])]*[\])]", " ", str(r.get("text", "")))   # [BLANK_AUDIO], (music)
        return re.sub(r"\s+", " ", t).strip()[:400]

    def think(self, question):
        c = self.cfg
        headers = {"Content-Type": "application/json"}
        key = os.environ.get("ASKBOX_LLM_KEY")   # only for a service that needs one. Never written to a file
        if key:
            headers["Authorization"] = "Bearer " + key
        body = {"model": c["llm_model"], "max_tokens": 160, "temperature": 0.3,
                "messages": [{"role": "system", "content": RULES.format(age=c["age"], language=c["language"])}, {"role": "user", "content": question}]}
        r = self._post(c["llm_url"].rstrip("/") + "/chat/completions", json.dumps(body).encode(), headers, "answer")
        try:
            return r["choices"][0]["message"]["content"] or ""
        except (KeyError, IndexError, TypeError) as e:
            raise Problem("The answer program sent something I cannot read.") from e

    def say(self, text):
        with tempfile.TemporaryDirectory() as d:
            out = os.path.join(d, "a.wav")
            cmd = [x.replace("{out}", out).replace("{text}", text) for x in self.cfg["tts_command"]]
            try:
                subprocess.run(cmd, check=True, timeout=50, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, cwd=self.folder.parent)
                data = pathlib.Path(out).read_bytes()
            except (OSError, subprocess.SubprocessError) as e:
                raise Problem(f"The text to speech program failed ({type(e).__name__}).") from e
        with wave.open(io.BytesIO(data)) as w:
            if w.getsampwidth() != 2 or w.getnchannels() != 1:
                raise Problem("The text to speech program has to make 16 bit mono sound.")
        return data

    # ---- one question --------------------------------------------------------------------

    def answer(self, question):
        """Returns (answer, kind). kind: answer, urgent, blocked, unclear."""
        if len(question.split()) < 1 or not re.search(r"\w", question):
            return "I did not hear that. Hold the button, wait for the light, and ask again.", "unclear"
        if is_urgent(question):
            return f"This sounds important. {self.cfg['call_for_help']} right now. I am only a machine and I cannot call anyone.", "urgent"
        if self._blocked(question):
            return "That is a good one for your family. I will put it on their list.", "blocked"
        a = tidy(self.think(question))
        if not a or self._blocked(a):
            return "That is a good one for your family. I will put it on their list.", "blocked"
        return a, "answer"

    def _blocked(self, text):
        return any(re.search(rf"\b{re.escape(w)}", text.lower()) for w in self.cfg["blocked"])

    def ask(self, sound):
        """Sound in, sound out. None means: not now."""
        if not self.open_now():
            return None
        with self.lock:
            question = self.hear(sound)
            a, kind = self.answer(question)
            if kind != "unclear":
                self.remember(question, a, kind)
            return self.say(a)


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *a, **k):
        return None


PAGE = (pathlib.Path(__file__).with_name("parent.html"))


class Handler(BaseHTTPRequestHandler):
    helper = None
    timeout = 70
    server_version = "AskBox"
    sys_version = ""

    def log_message(self, fmt, *args):
        pass                                    # no addresses or questions in the terminal

    def reply(self, code, body=b"", kind="text/plain; charset=utf-8"):
        if isinstance(body, str):
            body = body.encode()
        self.send_response(code)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        if body:
            self.send_header("Content-Type", kind)
        self.end_headers()
        self.wfile.write(body)

    def json(self, value):
        self.reply(200, json.dumps(value, ensure_ascii=False), "application/json")

    def parent(self):
        try:
            given = base64.b64decode(self.headers.get("Authorization", "").removeprefix("Basic ")).decode()
        except ValueError:
            given = ""
        if hmac.compare_digest(given.encode(), ("parent:" + self.helper.secret["parent_password"]).encode()):
            return True
        self.send_response(401)
        self.send_header("WWW-Authenticate", 'Basic realm="Ask Box"')
        self.send_header("Content-Length", "0")
        self.end_headers()
        return False

    def do_GET(self):
        if not self.parent():
            return
        h = self.helper
        if self.path == "/":
            self.reply(200, PAGE.read_bytes(), "text/html; charset=utf-8")
        elif self.path == "/state":
            h.forget_old()
            self.json({"settings": {k: h.cfg[k] for k in PARENT_CAN_CHANGE}, "today": h.asked_today(), "open": h.open_now(), "problem": h.last_problem,
                       "questions": h.entries()[-200:][::-1]})
        else:
            self.reply(404, "Not found")

    def do_POST(self):
        h = self.helper
        try:
            size = int(self.headers.get("Content-Length", ""))
        except ValueError:
            size = -1
        if not 0 <= size <= MAX_SOUND:
            self.close_connection = True
            return self.reply(413, "Too long")
        if self.path == "/ask":
            ok = hmac.compare_digest(self.headers.get("X-Box-Key", "").encode(), h.secret["box_key"].encode())
            body = self.rfile.read(size)
            if not ok:
                return self.reply(403, "Wrong box key")
            if body[:4] != b"RIFF":
                return self.reply(400, "Not a sound")
            try:
                sound = h.ask(body)
                h.last_problem = ""
            except Problem as e:
                h.last_problem = str(e)
                print("Problem:", e, flush=True)
                return self.reply(503, "Not working")
            return self.reply(204) if sound is None else self.reply(200, sound, "audio/wav")
        if not self.parent():
            return
        body = self.rfile.read(size)
        if self.headers.get("X-Ask") != "1":     # stops other web pages from using the parent's sign-in
            return self.reply(403, "No")
        try:
            data = json.loads(body or b"{}")
            if self.path == "/settings":
                h.save_settings(data)
                return self.reply(200, "Saved.")
            if self.path == "/try":
                a, kind = h.answer(str(data["question"])[:400])
                return self.json({"answer": a, "kind": kind})
            if self.path == "/delete":
                h.forget_all()
                return self.reply(200, "All questions are deleted.")
        except Problem as e:
            return self.reply(503, str(e))
        except (ValueError, KeyError, TypeError) as e:
            return self.reply(400, f"Not saved. {html.escape(str(e))}")
        self.reply(404, "Not found")


def my_address():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        try:
            s.connect(("192.0.2.1", 9))         # sends nothing: it only asks which network card would be used
            return s.getsockname()[0]
        except OSError:
            return "127.0.0.1"


def check(h):
    ok = True
    quiet = io.BytesIO()
    with wave.open(quiet, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000); w.writeframes(bytes(32000))
    spoken = [quiet.getvalue()]
    for name, job in (("text to speech", lambda: spoken.append(h.say("Why is the sky blue?")) or "made a sound"),
                      ("speech to text", lambda: "heard: " + h.hear(spoken[-1])),
                      ("answer", lambda: tidy(h.think("Why is the sky blue?")))):
        try:
            print(f"ok       {name}: {job()}")
        except Problem as e:
            ok = False
            print(f"PROBLEM  {name}: {e}")
    return ok


def main():
    h = Helper(pathlib.Path(__file__).resolve().parent / "data")
    if "--check" in sys.argv:
        sys.exit(0 if check(h) else 1)
    h.forget_old()
    Handler.helper = h
    here = f"http://{my_address()}:{h.cfg['port']}"
    print(f"Ask Box helper is running.\n  Parent page:  {here}   user: parent   password: {h.secret['parent_password']}\n"
          f"  For the box:  helper address {here}   box key {h.secret['box_key']}\nStop with Ctrl+C.", flush=True)
    try:
        ThreadingHTTPServer(("", h.cfg["port"]), Handler).serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
