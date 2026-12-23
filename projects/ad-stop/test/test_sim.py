"""Asks the Ad Stop program for the computer real questions over the network, and plays the DNS services it passes names to.

    python test_sim.py <path to the built sim_dns>            the short list only
    curl -s <address of a public list> | python test_sim.py <path to the built sim_dns> list

With "list", the public list comes in through the input, is counted here in a second way, and is handed on to the program.
Nothing is written to the disk. On Windows it also asks through nslookup, the look-up tool that comes with Windows.
"""
import os, random, socket, struct, subprocess, sys, threading, time

checks = failed = 0


def check(ok, what):
    global checks, failed
    checks += 1
    if not ok:
        failed += 1
        print("FAILED:", what)


def free_port():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


def question(name, kind=1, ident=None):
    ident = random.randrange(65536) if ident is None else ident
    body = b"".join(bytes([len(p)]) + p.encode() for p in name.strip(".").split(".")) + b"\0"
    return struct.pack(">HHHHHH", ident, 0x0100, 1, 0, 0, 0) + body + struct.pack(">HH", kind, 1), ident


def read_name(p, at):
    parts = []
    while p[at]:
        parts.append(p[at + 1:at + 1 + p[at]].decode())
        at += p[at] + 1
    return ".".join(parts).lower(), at + 1


def read_answer(p):
    ident, flags, qd, an, ns, ar = struct.unpack(">HHHHHH", p[:12])
    name, at = read_name(p, 12)
    kind = struct.unpack(">H", p[at:at + 2])[0]
    at += 4
    data = []
    for _ in range(an):
        at += 2 if p[at] >= 0xC0 else len(read_name(p, at)[0]) + 2
        rtype, rclass, ttl, size = struct.unpack(">HHIH", p[at:at + 10])
        data.append(p[at + 10:at + 10 + size])
        at += 10 + size
    return {"id": ident, "answer": bool(flags & 0x8000), "code": flags & 15, "name": name, "kind": kind, "data": data, "whole": at == len(p)}


class Service(threading.Thread):
    """A pretend DNS service. It gives every name the address 10.1.2.<its number>."""

    def __init__(self, number):
        super().__init__(daemon=True)
        self.number, self.silent, self.seen, self.rubbish = number, False, [], 0
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("127.0.0.1", 0))
        self.port = self.sock.getsockname()[1]
        self.last_from = None

    def run(self):
        while True:
            try:
                p, who = self.sock.recvfrom(2000)
            except OSError:
                return
            try:
                name, at = read_name(p, 12)
                kind = struct.unpack(">H", p[at:at + 2])[0]
            except (IndexError, struct.error, UnicodeDecodeError):
                self.rubbish += 1                           # like a real service: no answer to what it cannot read
                continue
            if p[2] & 0x78:
                self.rubbish += 1
                continue
            self.seen.append((name, kind, struct.unpack(">H", p[:2])[0]))
            self.last_from = who
            if self.silent or name.startswith("silent."):
                continue
            end = at + 4
            if kind == 1:
                reply = p[:2] + struct.pack(">HHHHH", 0x8180, 1, 1, 0, 0) + p[12:end] + b"\xc0\x0c" + struct.pack(">HHIH", 1, 1, 300, 4) + bytes([10, 1, 2, self.number])
            else:
                reply = p[:2] + struct.pack(">HHHHH", 0x8183 if kind == 12 else 0x8180, 1, 0, 0, 0) + p[12:end]
            self.sock.sendto(reply, who)


def main():
    sim = sys.argv[1]
    with_list = len(sys.argv) > 2 and sys.argv[2] == "list"
    listed, text = set(), b""
    if with_list:
        text = sys.stdin.buffer.read()
        for raw in text.splitlines():                      # counted here in the plainest way there is
            words = raw.decode("utf-8", "replace").split("#")[0].split()
            if len(words) >= 2 and words[0] in ("0.0.0.0", "127.0.0.1"):
                for w in words[1:]:
                    w = w.lower().rstrip(".")
                    if "." in w and not w.replace(".", "").isdigit() and not w.endswith((".local", ".localdomain")):
                        listed.add(w)
        print("  the list as it came in: %d bytes, %d different names" % (len(text), len(listed)))

    one, two = Service(1), Service(2)
    one.start(); two.start()
    port = free_port()
    proc = subprocess.Popen([sim, str(port), "127.0.0.1", str(one.port), "127.0.0.1", str(two.port)] + (["list"] if with_list else []),
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    if with_list:
        threading.Thread(target=lambda: (proc.stdin.write(text), proc.stdin.close()), daemon=True).start()
    else:
        proc.stdin.close()
    first = proc.stdout.readline().decode().strip()
    if with_list:
        print(" ", first)
        check(first.startswith("list: %d names" % len(listed)) and first.endswith("0 did not fit, in use"), "the program counted the same names: " + first)
        first = proc.stdout.readline().decode().strip()
    check(first == "ready", "the program started: " + first)

    me = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    me.bind(("127.0.0.1", 0))
    me.settimeout(1.5)

    def ask(name, kind=1, wait=1.5):
        p, ident = question(name, kind)
        me.settimeout(wait)
        me.sendto(p, ("127.0.0.1", port))
        try:
            while True:
                try:
                    r = read_answer(me.recvfrom(2000)[0])
                except (IndexError, struct.error, UnicodeDecodeError):
                    continue                                # an answer to rubbish we sent earlier
                if r["id"] == ident and r["name"] == name.lower().strip("."):
                    return r
        except socket.timeout:
            return None

    # names on the short list: answered here, and the service never hears of them
    r = ask("ad.doubleclick.net")
    check(r and r["answer"] and r["code"] == 0 and r["data"] == [b"\0\0\0\0"] and r["name"] == "ad.doubleclick.net" and r["whole"], "a stopped name gets 0.0.0.0")
    r = ask("AD.DoubleClick.NET", 28)
    check(r and r["code"] == 0 and r["data"] == [b"\0" * 16] and r["whole"], "a stopped name gets :: for IPv6")
    for kind in (65, 16, 5, 15):
        r = ask("pagead2.googlesyndication.com", kind)
        check(r and r["code"] == 0 and r["data"] == [] and r["whole"], "a stopped name has nothing of kind %d" % kind)
    for name in ("use-application-dns.net", "mask.icloud.com", "mask-h2.icloud.com"):
        r = ask(name)
        check(r and r["code"] == 3 and r["data"] == [], name + " does not exist")
    check(one.seen == [] and two.seen == [], "the services heard nothing of the stopped names")

    # other names: passed on under a new number, and the answer comes back under ours
    p, ident = question("Example.org")
    me.sendto(p, ("127.0.0.1", port))
    r = read_answer(me.recvfrom(2000)[0])
    check(r["id"] == ident and r["data"] == [bytes([10, 1, 2, 1])] and r["name"] == "example.org", "a passed name gets the answer of the service")
    check(len(one.seen) == 1 and one.seen[0][0] == "example.org" and two.seen == [], "the first service was asked, once")
    numbers = set()
    for i in range(200):
        r = ask("site%d.example.com" % i)
        check(r is not None and r["data"] == [bytes([10, 1, 2, 1])], "name %d of 200 passed" % i)
    numbers = {n for _, _, n in one.seen}
    check(len(numbers) > 190, "the numbers it uses towards the service are not all the same (%d different)" % len(numbers))
    r = ask("www.google.com", 12)
    check(r and r["code"] == 3, "a refusal of the service is passed back as it is")

    # an answer from somewhere else, with the right number, is not believed
    stranger = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    stranger.bind(("127.0.0.1", 0))
    p, ident = question("silent.bank.example")
    me.sendto(p, ("127.0.0.1", port))
    time.sleep(0.3)
    name, kind, theirs = one.seen[-1]
    check(name == "silent.bank.example", "the service got the question and keeps silent")
    q = p[12:]
    lie = struct.pack(">HHHHHH", theirs, 0x8180, 1, 1, 0, 0) + q + b"\xc0\x0c" + struct.pack(">HHIH", 1, 1, 300, 4) + bytes([6, 6, 6, 6])
    stranger.sendto(lie, one.last_from)
    me.settimeout(0.8)
    try:
        got = read_answer(me.recvfrom(2000)[0])
    except socket.timeout:
        got = None
    check(got is None, "a made-up answer from another address did not get through")
    one.sock.sendto(lie[:-4] + bytes([10, 1, 2, 1]), one.last_from)      # and the true one, late, still does
    me.settimeout(1.5)
    got = read_answer(me.recvfrom(2000)[0])
    check(got["id"] == ident and got["data"] == [bytes([10, 1, 2, 1])], "the real answer got through after it")

    # rubbish does no harm
    for i in range(300):
        me.sendto(os.urandom(random.randrange(1, 90)), ("127.0.0.1", port))
    time.sleep(0.3)
    r = ask("after.rubbish.example")
    check(r is not None and r["data"] == [bytes([10, 1, 2, 1])], "it still works after 300 packets of rubbish")
    time.sleep(4.6)                                         # the rubbish that was passed on gets no answer and is forgotten
    r = ask("later.example")
    check(r is not None and r["data"] == [bytes([10, 1, 2, 1])], "and it did not leave the first service because of them (%d reached it)" % one.rubbish)

    # the look-up tool of Windows, as a second opinion. It only asks on port 53, so a second copy of the program listens there
    if os.name == "nt":
        second = subprocess.Popen([sim, "53", "127.0.0.1", str(one.port), "127.0.0.1", str(two.port)], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE)
        if second.stdout.readline().decode().strip() != "ready":
            print("  port 53 is in use on this computer: nslookup was not asked")
        else:
            def nslookup(*args):
                r = subprocess.run(["nslookup", "-timeout=2", *args, "127.0.0.1"], capture_output=True, text=True, timeout=40)
                return " ".join((r.stdout + r.stderr).split())
            before = failed
            out = nslookup("-type=A", "stats.g.doubleclick.net.")
            check("0.0.0.0" in out and "stats.g.doubleclick.net" in out, "nslookup reads the stopped answer: " + out)
            out = nslookup("-type=AAAA", "stats.g.doubleclick.net.")
            check("::" in out, "nslookup reads the stopped IPv6 answer: " + out)
            out = nslookup("-type=A", "use-application-dns.net.")
            check("Non-existent domain" in out, "nslookup reads \"no such name\": " + out)
            out = nslookup("-type=A", "plain.example.org.")
            check("10.1.2.1" in out, "nslookup reads a passed answer: " + out)
            me.sendto(question("quit.adstop.test")[0], ("127.0.0.1", 53))
            second.wait(timeout=10)
            if failed == before:
                print("  nslookup reads the answers the same way")

    if with_list:
        sample = random.Random(5).sample(sorted(listed), 400)
        wrong = [n for n in sample if (lambda r: not r or r["data"] != [b"\0\0\0\0"])(ask(n))]
        check(wrong == [], "400 names taken from the list are stopped (not: %s)" % wrong[:5])
        for good in ("github.com", "en.wikipedia.org", "www.google.com", "www.youtube.com", "graph.facebook.com", "web.whatsapp.com", "www.prothomalo.com", "raw.githubusercontent.com"):
            r = ask(good)
            check(good not in listed and r and r["data"] == [bytes([10, 1, 2, 1])], good + " is passed")
        made_up = ["x%d.not-on-any-list-%d.example" % (i, i * 7) for i in range(400)]
        check(all((lambda r: r and r["data"] == [bytes([10, 1, 2, 1])])(ask(n)) for n in made_up), "400 made-up names are passed")

    # the first service stops answering: after three lost questions the second one is asked
    one.silent = True
    before = len(two.seen)
    for i in range(3):
        me.sendto(question("lost%d.example" % i)[0], ("127.0.0.1", port))
    time.sleep(4.6)
    r = ask("now.the.second.example")
    check(r is not None and r["data"] == [bytes([10, 1, 2, 2])] and len(two.seen) == before + 1, "the second service took over")

    me.sendto(question("quit.adstop.test")[0], ("127.0.0.1", port))
    tail = proc.stdout.read().decode()
    proc.wait(timeout=10)
    print("  " + tail.strip().replace("\n", "\n  "))
    check("service in use 2" in tail and "from strangers 1," in tail, "its own count of strangers and services")
    if failed:
        print("sim: %d of %d checks FAILED" % (failed, checks))
        sys.exit(1)
    print("sim: all %d checks passed" % checks)


main()
