#!/bin/bash
# รันบน GitHub Actions: เตรียม proot และระบบ Debian ARM64 ใส่ใน APK
set -euo pipefail
A="$PWD/native/app/src/main/assets"; W=$(mktemp -d); mkdir -p "$A/proot"

# proot จากคลังของ Termux (GPL-2.0)
BASE=https://packages.termux.dev/apt/termux-main
curl -fsSL "$BASE/dists/stable/main/binary-aarch64/Packages" -o "$W/Packages"
for p in proot libtalloc libandroid-shmem; do
  f=$(awk -v RS= -v p="$p" '$0 ~ "(^|\n)Package: " p "\n"' "$W/Packages" | awk '/^Filename:/{print $2; exit}')
  [ -n "$f" ] || { echo "ไม่พบแพ็กเกจ $p"; exit 1; }
  echo "$p -> $f"
  curl -fsSL "$BASE/$f" -o "$W/$p.deb"
  dpkg-deb -x "$W/$p.deb" "$W/x"
  dpkg-deb -f "$W/$p.deb" Package Version Depends
done
U="$W/x/data/data/com.termux/files/usr"
cp "$U/bin/proot" "$A/proot/proot"
cp "$U/libexec/proot/loader" "$A/proot/loader"
cp -L "$U/lib/libtalloc.so.2" "$A/proot/libtalloc.so.2"
cp -L "$U/lib/libandroid-shmem.so" "$A/proot/libandroid-shmem.so"
readelf -d "$A/proot/proot" | grep NEEDED

# Debian ARM64 + Hangover (Wine สำหรับ ARM64, LGPL-2.1)
url=$(curl -fsSL -H "Authorization: Bearer $GH_TOKEN" https://api.github.com/repos/AndreRH/hangover/releases/latest \
  | jq -r '.assets[].browser_download_url | select(test("debian13_trixie.*arm64\\.tar$"))' | head -n1)
[ -n "$url" ] || { echo "ไม่พบไฟล์ Hangover สำหรับ Debian 13"; exit 1; }
echo "HANGOVER $url"
mkdir "$W/hg"
curl -fsSL "$url" -o "$W/hg.tar"
tar -xf "$W/hg.tar" -C "$W/hg"
ls "$W/hg"

docker run --platform linux/arm64 --name tabnux -v "$W/hg:/hg:ro" debian:trixie-slim bash -ec '
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends /hg/*.deb \
    tigervnc-standalone-server fonts-dejavu-core fonts-thai-tlwg libfreetype6 libfontconfig1 \
    libx11-6 libxext6 libxrender1 libxrandr2 libxi6 libxcursor1 libxfixes3 libxcomposite1 libxinerama1 >/tmp/apt.log || { tail -40 /tmp/apt.log; exit 1; }
  apt-get clean
  rm -rf /var/lib/apt/lists/* /usr/share/man/* /tmp/*
  command -v wine wineboot wineserver Xtigervnc
'
# ชุดไฟล์เสียง (PulseAudio) แยกไว้ เครื่องที่ติดตั้งแล้วจะได้ไม่ต้องติดตั้งระบบใหม่
docker commit tabnux tabnux-base >/dev/null
docker run --platform linux/arm64 --name tabnux-audio tabnux-base bash -ec '
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends pulseaudio >/tmp/apt.log || { tail -40 /tmp/apt.log; exit 1; }
  apt-get clean; rm -rf /var/lib/apt/lists/* /usr/share/man/* /tmp/*
  command -v pulseaudio
'
docker diff tabnux-audio | awk '$2 ~ "^/(usr|etc)/" && $2 !~ "^/etc/(ld[.]so[.]cache|passwd|group|shadow|gshadow|subuid|subgid)-?$" {print $2}' | sort > "$W/diff.txt"
docker commit tabnux-audio tabnux-sound >/dev/null
docker run --rm --platform linux/arm64 -v "$W:/out" tabnux-sound bash -ec '
  while read -r f; do if [ -L "$f" ] || [ -f "$f" ]; then echo ".$f"; fi; done < /out/diff.txt > /tmp/files
  tar -C / --hard-dereference -cf /out/audio.tar -T /tmp/files
'
cp "$W/audio.tar" "$A/audio.tar"; ls -l "$A/audio.tar"
# ลองวางชุดเสียงทับระบบเดิม (แบบเดียวกับเครื่องที่อัปเดตแอป) แล้วต้องรันได้
docker run --rm --platform linux/arm64 -v "$W:/out:ro" tabnux-base bash -ec '
  tar -C / -xf /out/audio.tar
  pulseaudio --version
  pulseaudio -n -D --exit-idle-time=-1 --disable-shm=true --system=false \
    -L "module-pipe-sink file=/tmp/audio.fifo format=s16le rate=44100 channels=2" || { echo "PulseAudio เปิดไม่ได้"; exit 1; }
  sleep 3; test -p /tmp/audio.fifo
'


docker export tabnux-audio -o "$W/rootfs.tar"
# คืนพื้นที่ดิสก์ก่อนแตกไฟล์
docker rm -f tabnux tabnux-audio >/dev/null
docker rmi -f tabnux-sound tabnux-base >/dev/null
mkdir "$W/root"
sudo tar -xf "$W/rootfs.tar" -C "$W/root"
sudo rm -rf "$W/rootfs.tar" "$W/hg" "$W/hg.tar" "$W/root/.dockerenv" "$W/root/dev" "$W/root/hg"
sudo mkdir "$W/root/dev"
echo "nameserver 8.8.8.8" | sudo tee "$W/root/etc/resolv.conf" >/dev/null
sudo du -sh "$W/root"
# ฟอนต์ Tahoma ของ Wine เติมอักษรไทยจาก Waree (ใช้ได้ทั้ง Notepad และ Chrome)
pip install -q --break-system-packages fonttools
T="$(sudo find "$W/root" -name tahoma.ttf -path '*wine*' | head -n1)"
[ -n "$T" ] || { echo "ไม่พบฟอนต์ Tahoma ของ Wine"; exit 1; }
WINEFONTS="$(dirname "${T#$W/root}")"
echo "ฟอนต์ของ Wine อยู่ที่ $WINEFONTS"
printf '%s' "$WINEFONTS" > "$A/winefonts.path"
TH="$W/root/usr/share/fonts/truetype/tlwg"
python3 native/native-src/thaifont.py "$T" "$TH/Waree.ttf" "$A/tahoma.ttf"
python3 native/native-src/thaifont.py "$(dirname "$T")/tahomabd.ttf" "$TH/Waree-Bold.ttf" "$A/tahomabd.ttf"
ls -l "$A"/*.ttf
# Android ห้ามสร้าง hard link จึงเปลี่ยนเป็นไฟล์สำเนา
sudo tar --hard-dereference -C "$W/root" -czf "$A/rootfs.bin" .
sudo chmod 644 "$A/rootfs.bin"
ls -lh "$A/rootfs.bin"

# ข้อมูลภาษาไทย (th_TH.UTF-8) สำหรับ Debian ARM64
docker run --rm --platform linux/arm64 -v "$W:/out" debian:trixie-slim bash -ec '
  apt-get update -qq && apt-get install -y -qq --no-install-recommends locales >/dev/null
  mkdir /tmp/l && localedef --no-archive -i th_TH -f UTF-8 /tmp/l/th_TH.utf8
  tar -C /tmp/l --hard-dereference -cf /out/th_TH.tar th_TH.utf8
'
cp "$W/th_TH.tar" "$A/th_TH.tar"; ls -l "$A/th_TH.tar"

# ตัวช่วยพิมพ์ฝั่ง Windows (คอมไพล์เป็น ARM64)
curl -fsSL https://github.com/mstorsjo/llvm-mingw/releases/download/20250319/llvm-mingw-20250319-ucrt-ubuntu-20.04-x86_64.tar.xz -o "$W/mingw.tar.xz"
mkdir "$W/mingw"; tar -xf "$W/mingw.tar.xz" -C "$W/mingw" --strip-components=1
"$W/mingw/bin/aarch64-w64-mingw32-clang" -O2 -s -mwindows -Wall native/native-src/tabtype.c \
  -o "$A/tabtype.exe" -lole32 -lshell32 -luuid -luser32
# เดสก์ท็อปและเมนูคลิกขวาของ Tabnux
"$W/mingw/bin/aarch64-w64-mingw32-clang" -O2 -s -mwindows -municode -Wall native/native-src/tabdesk.c \
  -o "$A/tabdesk.exe" -lole32 -lshell32 -lshlwapi -luuid -luser32 -lgdi32

# 7-Zip สำหรับ Debian ARM64 (LGPL-2.1)
docker run --rm --platform linux/arm64 -v "$W:/out" debian:trixie-slim bash -ec '
  apt-get update -qq && apt-get install -y -qq --no-install-recommends 7zip >/dev/null
  cp /usr/lib/7zip/7z /usr/lib/7zip/7z.so /out/
  mkdir /tmp/t && cp /out/7z /out/7z.so /tmp/t/ && /tmp/t/7z i | grep -i -m1 "7-Zip"
'
cp "$W/7z" "$A/7z"
cp "$W/7z.so" "$A/7z.so"
cp native/native-src/unchrome.sh "$A/unchrome.sh"
ls -l "$A/tabtype.exe" "$A/7z" "$A/7z.so"
