#!/bin/bash
# รันในคอนเทนเนอร์ Debian ARM64: เปิดเดสก์ท็อป Tabnux และ Chrome บน Wine จริง แล้วจับภาพหน้าจอ
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends /hg/*.deb tigervnc-standalone-server fonts-dejavu-core \
  fonts-thai-tlwg libfreetype6 libfontconfig1 libx11-6 libxext6 libxrender1 libxrandr2 libxi6 libxcursor1 \
  libxfixes3 libxcomposite1 libxinerama1 7zip imagemagick x11-utils procps xdotool pulseaudio python3-fonttools locales ca-certificates curl >/tmp/apt.log || { tail -30 /tmp/apt.log; exit 1; }
curl -fsSL https://dl.google.com/dl/chrome/install/googlechromestandaloneenterprise_arm64.msi -o /tmp/chrome.msi
export HOME=/root DISPLAY=:1 LANG=C.UTF-8 WINEDEBUG=err+all LIBGL_ALWAYS_SOFTWARE=1 WINEDLLOVERRIDES='mscoree,mshtml,winemenubuilder.exe='
localedef --no-archive -i th_TH -f UTF-8 /usr/lib/locale/th_TH.utf8
Xtigervnc :1 -geometry 960x640 -depth 24 -SecurityTypes None -rfbport -1 -rfbunixpath /tmp/vnc.sock -FrameRate 30 -nolisten tcp -extension MIT-SHM -extension DRI3 >/out/x.log 2>&1 &
first=$!
sleep 3
wineboot -i >/out/boot.log 2>&1
c=/root/.wine/drive_c
Z=/usr/lib/7zip/7z sh /src/unchrome.sh /tmp/chrome.msi $c/Chrome >/out/unchrome.log 2>&1
T=$(find / -xdev -name tahoma.ttf -path '*wine*' | head -n1); D=$(dirname $T); TH=/usr/share/fonts/truetype/tlwg
python3 /src/thaifont.py $T $TH/Waree.ttf /tmp/t.ttf; python3 /src/thaifont.py $D/tahomabd.ttf $TH/Waree-Bold.ttf /tmp/b.ttf
cp /tmp/t.ttf $T; cp /tmp/b.ttf $D/tahomabd.ttf
mkdir /tmp/dl; touch '/tmp/dl/ทดสอบภาษาไทย ที่นี่.txt' /tmp/dl/english.txt; ln -sfn /tmp/dl /root/.wine/dosdevices/d:
desk='C:\windows\explorer.exe /desktop=Tabnux,960x640'
{ printf 'REGEDIT4\r\n'; for n in PlugPlay winebus wineusb Spooler; do
    printf '\r\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\%s]\r\n"Start"=dword:00000004\r\n' $n; done; } > $c/svc.reg
wine regedit 'C:\svc.reg'
cat > $c/tone.html <<'HTML'
<body style="height:100vh;margin:0;background:#cde;font:40px sans-serif" onclick="var a=new AudioContext(),o=a.createOscillator(),g=a.createGain();g.gain.value=0.6;o.connect(g).connect(a.destination);o.start();o.stop(a.currentTime+10);document.body.textContent='playing'">tap for sound</body>
HTML
cp /bin-win/tabtype.exe /bin-win/tabdesk.exe /bin-win/beep.exe /bin-win/winlist.exe $c/
wineserver -k; kill $first; sleep 5
rm -rf /tmp/.X1-lock /tmp/.X11-unix /tmp/vnc.sock
Xtigervnc :1 -geometry 960x640 -depth 24 -SecurityTypes None -rfbport -1 -rfbunixpath /tmp/vnc.sock -nolisten tcp -extension MIT-SHM -extension DRI3 >/dev/null 2>&1 &
sleep 3
export TZ='<+0700>-7:00' LC_CTYPE=th_TH.UTF-8 LC_MESSAGES=C.UTF-8 PULSE_SERVER=unix:/tmp/pulse.sock PULSE_RUNTIME_PATH=/tmp/pulse PULSE_STATE_PATH=/tmp/pulse-state
export PULSE_LATENCY_MSEC=100
pulseaudio -n --daemonize=no --exit-idle-time=-1 --use-pid-file=no --disable-shm=yes -L 'module-pipe-sink file=/tmp/audio.fifo format=s16le rate=48000 channels=2 use_system_clock_for_timing=yes' -L 'module-native-protocol-unix socket=/tmp/pulse.sock auth-anonymous=1' >/out/pulse.log 2>&1 &
sleep 3
cat > /tmp/listen.py <<'PY'
import array, os, time
began = None
s = os.open('/tmp/audio.fifo', os.O_RDONLY)
peak = total = loud = quiet = gaps = 0
late = 0.0; chunk = 0; last = time.time()
while True:
    b = os.read(s, 65536)
    if not b: break
    now = time.time(); wait = now - last; last = now
    if began is None: began = now
    a = array.array('h', b[:len(b)//2*2]); total += len(b)
    for i in range(0, len(a), 480):          # ช่วงละ 5 มิลลิวินาที
        m = max(map(abs, a[i:i+480])); peak = max(peak, m)
        if m > 500:
            loud += len(a[i:i+480]) * 2
            if 0 < quiet < 200: gaps += 1      # เงียบสั้น ๆ คั่นกลางเสียง = สะดุด
            quiet = 0
        elif loud: quiet += 1
    if total > 192000: late = max(late, wait); chunk = max(chunk, len(b))
    open('/out/audio.txt', 'w').write('bytes %d loud-seconds %.1f peak %d gaps %d max-wait %.3f max-chunk %d speed %.2f\n'
        % (total, loud / 192000, peak, gaps, late, chunk, total / 192000 / max(now - began, 0.1)))
PY
python3 /tmp/listen.py &
wine $desk 'C:\tabtype.exe' --setup
wine $desk 'C:\tabtype.exe' 'Z:\tmp\type.txt' 'Z:\tmp\closed' &
sleep 5
wine $desk 'C:\tabdesk.exe' >/out/tabdesk.log 2>&1 &
sleep 25
shot() { sleep "$1"; import -window root /out/$2.png; }
wine $desk 'C:\beep.exe'; sleep 2; cp /out/audio.txt /out/audio-beep.txt
shot 1 1-desktop
xdotool mousemove 22 620 click 1; shot 4 2-start
xdotool mousemove 300 300; xdotool mousemove 22 620 click 1; sleep 2
xdotool mousemove 45 120 click --repeat 2 --delay 150 1; shot 45 3-chrome
# เสียงจาก Chrome เอง
wine $desk 'C:\Chrome\chrome.exe' 'file:///C:/tone.html' & sleep 15
xdotool mousemove 480 400 click 1; sleep 14; cp /out/audio.txt /out/audio-chrome.txt; shot 0 7-tone
xdotool key ctrl+w; sleep 3
# ปุ่มขยายเต็มจอของ Chrome ต้องไม่บังแถบงาน
xdotool mousemove 876 30 click 1; shot 8 4-maximized
ps -e -o pid=,ppid=,nlwp=,args= | grep -v -e 'ps -e' > /out/ps.txt
wine $desk 'C:\winlist.exe'
xdotool mousemove 22 620 click 1; shot 4 5-start-over-chrome
xwininfo -root -tree > /out/xtree.txt
wine $desk 'C:\winlist.exe' 'Z:\out\windows-start.txt'; sleep 10
# กดขยายอีกครั้งต้องกลับเป็นขนาดเดิม
xdotool mousemove 700 200 click 1; sleep 2; xdotool mousemove 880 20 click 1; shot 8 6-restored
wine $desk 'C:\winlist.exe'
sleep 10
for f in /out/*.log; do tail -c 6000 $f > $f.t; mv $f.t $f; done
find /out -size 0 -delete
