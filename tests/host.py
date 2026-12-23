"""Run in a Visual Studio developer shell, or with g++ on a POSIX host."""
from pathlib import Path
import os
import subprocess

root = Path(__file__).resolve().parents[1]
flags = [s.strip()[2:] for s in (root/'platformio.ini').read_text().splitlines()
         if s.strip().startswith('-D')]
path = root/'.pio'/'host-tests'
path.mkdir(parents=True,exist_ok=True)
for h in 'Arduino TFT_eSPI esp_timer esp_system esp_heap_caps esp_memory_utils Wire Preferences WiFi esp_sntp'.split():
    (path/(h+'.h')).touch()
binary = path/('test.exe' if os.name=='nt' else 'test')
if os.name=='nt':
    cmd = ['cl','/nologo','/EHsc','/std:c++17','/Fe:'+str(binary)]
else:
    cmd = ['g++','-std=c++17','-o',str(binary)]
cmd += ['-D'+s for s in flags]+['-I'+str(path),'-I'+str(root/'include'),str(root/'tests/host.cpp')]
subprocess.run(cmd, cwd=path,check=True)
subprocess.run([str(binary)],cwd=path,check=True)
cmd[1:1]=['-DTEST_ONLINE','-DWIFI_SSID="fixture"','-DWIFI_PASS="fixture"']
subprocess.run(cmd,cwd=path,check=True)
subprocess.run([str(binary)],cwd=path,check=True)
