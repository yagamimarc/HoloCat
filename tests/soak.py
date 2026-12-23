"""Run on an already flashed board. No WiFi or NVS changes."""
import argparse
import re
import time
import serial

parser = argparse.ArgumentParser()
parser.add_argument("port")
parser.add_argument("--rounds", type=int, default=10)
args = parser.parse_args()
board = serial.Serial(args.port, 115200, timeout=.05, write_timeout=1)
start = time.monotonic()
previous = 0
failures = []

def wait(target):
    time.sleep(max(0, target-time.monotonic()))

def ask(command, expected):
    board.write((command+"\n").encode())
    end = time.monotonic()+1.5
    buf = b""
    while time.monotonic()<end:
        buf += board.read(max(1,board.in_waiting))
        if expected.encode() in buf and buf.endswith(b"\n"):
            break
    text = buf.decode("ascii","ignore").strip().replace("\r","").replace("\n"," ")
    if expected not in text or "Guru Meditation" in text:
        raise RuntimeError((command,text))
    return text

def log(text):
    print("%7.1f "%(time.monotonic()-start)+text,flush=True)

def health():
    global previous
    text=ask("pet health","NTP=")
    log(text)
    current=int(re.search(r"Uptime=(\d+)",text)[1])
    if current<previous:
        raise RuntimeError("Unexpected reboot")
    previous=current

scenes=[
 ("poke_cat",30,[(1,"REACT_TAP"),(8,"REACT_TILT"),(13,"REACT_TILT"),(18,"CARE_POOP"),(25,"IDLE_CALM")]),
 ("storm_night",60,[(3,"IDLE_CALM"),(16,"IDLE_CALM"),(23,"ENV_STORM"),(37,"SLEEP_LIGHT"),(44.6,"SLEEP_LIGHT"),(50.5,"REACT_SHAKE"),(53,"grumpy=1")]),
 ("full_day",90,[(3,"SLEEP_DEEP"),(34,"IDLE_CALM"),(52,"ENV_HOT"),(63,"IDLE_CALM"),(69,"CARE_HUNGRY"),(74,"IDLE_CALM"),(88,"SLEEP_DEEP")])]
try:
    time.sleep(2.5)
    board.reset_input_buffer()
    log(ask("help","pet health"))
    log(ask("demo stop","OK"))
    log(ask("pet status","hud="))
    log(ask("pet health reset","OK"))
    health()
    for i in range(args.rounds):
        for name,duration,checks in scenes:
            base=time.monotonic()
            log(ask("demo run "+name,"OK demo"))
            for offset,expected in checks:
                wait(base+offset)
                result=ask("pet status","hud=")
                log(result)
                if expected not in result:
                    failures.append((i,name,offset,expected))
            wait(base+duration+.45)
            result=ask("pet status","hud=")
            if "mask=0x0 " not in result or "scale=1 " not in result:
                failures.append((i,name,"cleanup"))
            health()
    log("END failures="+repr(failures))
    if failures:
        raise SystemExit(1)
finally:
    board.close()
