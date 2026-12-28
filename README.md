# Tabnux

แอป Android ที่รันโปรแกรม Windows บนแท็บเล็ต ARM64 โดยไม่ต้อง root (ติดตั้ง APK ไฟล์เดียว)

An Android app that runs Windows programs on ARM64 tablets without root, in a single APK.

**ดาวน์โหลด:** หน้า [Releases](../../releases/latest)

## ทำอะไรได้
- หน้า desktop, แถบงาน, เมนูเริ่ม และเมนูคลิกขวา
- พิมพ์ภาษาไทย, คลิปบอร์ด, เสียง
- หน้าจัดการพื้นที่: ฝากไฟล์ขึ้นคลาวด์และดึงกลับ

## ข้อควรรู้
- ยังเป็นรุ่นทดลอง ทดสอบบน Galaxy Tab S9 FE 5G เครื่องเดียว บางอย่างอาจไม่ทำงาน
- ใช้ที่ว่างอย่างน้อย 4 GB
- ยังไม่มีการเร่งด้วยชิปกราฟิก
- ปุ่มทดสอบ Google Chrome จะดาวน์โหลดจาก Google โดยตรง (ไม่ได้รวมมาใน APK) และรันแบบปิด sandbox อย่าล็อกอินบัญชีสำคัญ

## โปรแกรมของผู้อื่นที่รวมอยู่ใน APK
แต่ละโปรแกรมอยู่ภายใต้สัญญาอนุญาตของเจ้าของ ซอร์สโค้ดอยู่ตามลิงก์

| โปรแกรม | สัญญาอนุญาต | ซอร์ส |
|---|---|---|
| proot (รุ่น Termux) | GPL-2.0 | https://github.com/termux/proot |
| talloc | LGPL-3.0 | https://talloc.samba.org |
| libandroid-shmem | BSD-3-Clause | https://github.com/termux/libandroid-shmem |
| Wine / Hangover | LGPL-2.1 | https://github.com/AndreRH/hangover |
| Box64 | MIT | https://github.com/ptitSeb/box64 |
| Debian และแพ็กเกจต่าง ๆ | ตามแต่ละแพ็กเกจ | https://sources.debian.org |
| TigerVNC | GPL-2.0 | https://github.com/TigerVNC/tigervnc |
| PulseAudio | LGPL-2.1 | https://gitlab.freedesktop.org/pulseaudio/pulseaudio |
| ฟอนต์ Waree (TLWG) | GPL พร้อมข้อยกเว้นสำหรับฟอนต์ | https://github.com/tlwg/fonts-tlwg |
| 7-Zip | LGPL-2.1 | https://www.7-zip.org |

Tabnux ไม่เกี่ยวข้องกับ Microsoft, Google หรือเจ้าของโปรแกรมข้างต้น

## สร้าง APK เอง
Actions → **Build Tabnux Native APK** → Run workflow

หมายเหตุ: APK ที่สร้างเองจะใช้กุญแจเซ็นคนละดอก จึงติดตั้งทับรุ่นใน Releases ไม่ได้

## สัญญาอนุญาตของโค้ด Tabnux
[MIT](LICENSE): นำไปใช้ แก้ไข และแจกต่อได้ รวมถึงเชิงพาณิชย์ โดยต้องคงข้อความลิขสิทธิ์ไว้

ครอบคลุมเฉพาะโค้ดของ Tabnux โปรแกรมของผู้อื่นในตารางด้านบนยังอยู่ภายใต้สัญญาอนุญาตเดิม
