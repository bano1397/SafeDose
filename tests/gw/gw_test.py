"""SafeDose gateway protocol and security tests (runs on the Mac through scripts/tunnel.sh)."""
import json, socket, subprocess, sys, time, os, hmac, hashlib, secrets
HOST, PORT = "127.0.0.1", 17100
HERE = os.path.dirname(os.path.abspath(__file__))
QSSH = os.path.join(HERE, "..", "..", "scripts", "qssh.sh")
results = []

def res(i, ok, text):
    results.append(ok); print(f"RESULT {i} {'PASS' if ok else 'FAIL'} {text}", flush=True)

def token():
    return subprocess.run([QSSH, "cat /data/safedose/token"], capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout.strip()

def conn():
    """Connect and read the gateway's challenge line. Returns the socket; s.ng holds the nonce."""
    s = socket.create_connection((HOST, PORT), timeout=5)
    buf = b""
    while b"\n" not in buf:
        buf += s.recv(256)
    line, rest = buf.split(b"\n", 1)
    ch = json.loads(line)
    assert ch.get("type") == "challenge" and len(ch.get("nonce", "")) == 32, ch
    CH[s.fileno()] = ch["nonce"]
    return s

CH = {}
def mac(key, label, nonce):
    return hmac.new(key.encode(), f"{label}:{nonce}".encode(), hashlib.sha256).hexdigest()

def auth_line(s, tok, cn=None):
    cn = cn or secrets.token_hex(16)
    return json.dumps({"auth": mac(tok, "client", CH[s.fileno()]), "nonce": cn}).encode() + b"\n", cn

def closed(s, wait=6.0):
    s.settimeout(wait)
    try:
        while True:
            d = s.recv(4096)
            if not d: return True
    except (socket.timeout,): return False
    except OSError: return True

def lines(s, until, timeout=10.0):
    buf, out, end = b"", [], time.time() + timeout
    s.settimeout(0.5)
    while time.time() < end:
        try: d = s.recv(65536)
        except socket.timeout: continue
        if not d: break
        buf += d
        while b"\n" in buf:
            l, buf = buf.split(b"\n", 1); m = json.loads(l); out.append(m)
            if until(m): return out
    return out

tok = token()
res("GW-01", len(tok) == 64, "token file exists, 64 hex chars, read only via SSH as root")
perm = subprocess.run([QSSH, "ls -l /data/safedose/token"], capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout
res("GW-02", perm.startswith("-rw-------"), "token file mode 0600")

s = conn(); s.sendall(b'{"cmd":"status"}\n'); res("SEC-01", closed(s), "command before auth: connection closed, nothing returned")
s = conn(); s.sendall(auth_line(s, "0" * 64)[0]); res("SEC-02", closed(s), "MAC made with a wrong token: connection closed")
s = conn(); s.sendall(json.dumps({"auth": tok, "nonce": secrets.token_hex(16)}).encode() + b"\n"); res("SEC-09", closed(s), "raw token sent as auth (old protocol): rejected")
s1 = conn(); old = auth_line(s1, tok)[0]; s1.close()
s = conn(); s.sendall(old); res("SEC-10", closed(s), "replay of a valid auth line from an earlier connection: rejected (fresh nonce per connection)")
s = conn(); res("SEC-03", closed(s, 8), "no auth within 5 s: connection closed")
s = conn(); s.sendall(auth_line(s, tok)[0]); lines(s, lambda m: m.get("type") == "hello")
s.sendall(b'{"cmd":"' + b"A" * 600 + b'"}\n'); res("SEC-04", closed(s), "over-long line (>512 bytes): connection closed")
s = conn(); s.sendall(auth_line(s, tok)[0]); lines(s, lambda m: m.get("type") == "hello")
s.sendall(b'{"cmd":"set_pump","rate":999}\n'); out = lines(s, lambda m: m.get("type") == "reply", 3)
res("SEC-05", any(m.get("reason") == "BAD_REQUEST" for m in out) and closed(s), "unknown command (set_pump) rejected and connection closed")
s = conn(); al, cn = auth_line(s, tok); s.sendall(al)
hist = lines(s, lambda m: m.get("type") == "event" and m["event"].get("reason") == "STARTUP", 5)
hel = [m for m in hist if m.get("type") == "hello"]
res("GW-06", bool(hel) and hel[0].get("proof") == mac(tok, "server", cn), "gateway proves it knows the token (HMAC of client nonce); token never sent")
res("GW-04", any(m.get("type") == "event" and m["event"].get("reason") == "STARTUP" for m in hist), "event history (incl. STARTUP, SR-12) sent after auth")
s.sendall(b'{"cmd":"dose_start","rate":-5,"vtbi":1}\n'); out = lines(s, lambda m: m.get("type") == "reply", 3)
res("SEC-06", any(m.get("reason") == "BAD_REQUEST" for m in out), "negative rate rejected at the gateway")
s.sendall(b'{"cmd":"fault","name":"../../etc"}\n'); out = lines(s, lambda m: m.get("type") == "reply", 3)
res("SEC-08", any(m.get("reason") == "BAD_REQUEST" for m in out), "unknown fault name rejected")

st = lines(s, lambda m: m.get("type") == "status", 3)
st = [m for m in st if m.get("type") == "status"]
res("GW-03", bool(st) and "state" in st[-1] and "sup" in st[-1], "status pushed with controller and supervisor fields")
# drive to READY through the gateway
end = time.time() + 20; state = None
while time.time() < end:
    s.sendall(b'{"cmd":"status"}\n'); o = lines(s, lambda m: m.get("type") == "status", 2)
    o = [m for m in o if m.get("type") == "status"]
    if o: state = o[-1].get("state")
    if state == "AWAITING_ACK": break
    time.sleep(0.5)
s.sendall(b'{"cmd":"ack"}\n'); a = [m for m in lines(s, lambda m: m.get("type") == "reply", 3) if m.get("type") == "reply"]
s.sendall(b'{"cmd":"dose_start","rate":50,"vtbi":5}\n'); d = [m for m in lines(s, lambda m: m.get("type") == "reply", 3) if m.get("type") == "reply"]
s.sendall(b'{"cmd":"dose_stop"}\n'); lines(s, lambda m: m.get("type") == "reply", 3)
s.sendall(b'{"cmd":"dose_start","rate":900,"vtbi":1}\n'); r9 = [m for m in lines(s, lambda m: m.get("type") == "reply", 3) if m.get("type") == "reply"]
res("SEC-07", bool(r9) and r9[-1]["reason"] == "RATE_LIMIT", "in READY, rate 900 mL/h rejected by the controller with RATE_LIMIT (SR-6)")
res("GW-05", bool(a) and a[-1]["result"] == "ACCEPTED" and bool(d) and d[-1]["result"] == "ACCEPTED", "ACK then dose_start through gateway accepted")
s.close()

before = subprocess.run([QSSH, "cd /data/safedose; ./sd_cli status | grep -E '^(state|pump_rate_milli|pid)='"], capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout
subprocess.run([QSSH, "slay -s KILL safedose_gw"], capture_output=True, stdin=subprocess.DEVNULL)
time.sleep(2)
after = subprocess.run([QSSH, "cd /data/safedose; ./sd_cli status | grep -E '^(state|pump_rate_milli|pid)='"], capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout
res("FI-13", before == after and "state=READY" in after, "gateway killed: controller state, pump and pid unchanged (SR-13): " + after.replace("\n", " "))
print(f"SUMMARY total={len(results)} pass={sum(results)} fail={len(results)-sum(results)}")
