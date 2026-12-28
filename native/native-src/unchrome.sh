#!/bin/sh
# แตก Chrome ออกจากตัวติดตั้ง MSI โดยไม่รันตัวติดตั้ง (ซึ่งล้มเหลวใน Wine)
# ใช้: unchrome.sh <ไฟล์.msi> <โฟลเดอร์ปลายทาง>
set -u
Z=${Z:-7zz}
work="$2.work"
rm -rf "$work" "$2"
mkdir -p "$work"
"$Z" x -y -o"$work/0" "$1" >/dev/null
for depth in 1 2 3 4 5 6; do
  exe=$(find "$work" -type f -name chrome.exe | head -n1)
  [ -n "$exe" ] && break
  find "$work" -type f -size +1M ! -name '*.done' | while IFS= read -r f; do
    [ -e "$f.done" ] && continue
    "$Z" x -y -o"$f.d" "$f" >/dev/null 2>&1 || rm -rf "$f.d"
    : > "$f.done"
  done
done
exe=$(find "$work" -type f -name chrome.exe | head -n1)
if [ -z "$exe" ]; then
  echo "chrome.exe not found. Files:"
  find "$work" -type f -size +1M | head -20
  rm -rf "$work"
  exit 1
fi
mv "$(dirname "$exe")" "$2"
rm -rf "$work"
