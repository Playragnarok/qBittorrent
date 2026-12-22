# qBittorrent Evolution

[![Release](https://github.com/Playragnarok/qBittorrent/actions/workflows/release.yaml/badge.svg)](https://github.com/Playragnarok/qBittorrent/releases/latest)

**qBittorrent Evolution** คือโปรแกรมดาวน์โหลดและแชร์ไฟล์ผ่านโปรโตคอล [BitTorrent](https://en.wikipedia.org/wiki/BitTorrent) ที่พัฒนาต่อยอดจาก [qBittorrent](https://www.qbittorrent.org) ด้วย C++ / Qt และ [libtorrent](https://libtorrent.org/) โดยเน้นหน้าตาที่เรียบง่าย ใช้งานสะดวก และมีเฉพาะเวอร์ชัน GUI เท่านั้น (ไม่มีรุ่น `nox`) เพื่อป้องกันความสับสนของเวอร์ชัน

## จุดเด่น

- **อินเทอร์เฟซที่ปรับปรุงใหม่** — ปรับแต่งสไตล์และไอคอนให้ดูสะอาดตา รองรับการปรับเปลี่ยนตามธีมระบบบน macOS
- **จัดการคิวดาวน์โหลดได้สะดวก** — ลดความซับซ้อนของมุมมองรายการทอร์เรนต์ พร้อมคำสั่งเลื่อนลำดับคิว (ขึ้น / ลง / บนสุด / ล่างสุด)
- **ตรวจสอบอัปเดตได้ทุกแพลตฟอร์ม** — เช็กเวอร์ชันใหม่ผ่าน GitHub Releases ได้โดยตรงจากตัวแอปทั้ง Linux, macOS และ Windows
- **ไม่มีความสับสนเรื่องเวอร์ชัน** — เผยแพร่เฉพาะรุ่น GUI (`qBittorrent Evolution`) เท่านั้น ไม่มีรุ่น `nox`

## ระบบปฏิบัติการที่รองรับ

| ลำดับ | ระบบปฏิบัติการ | สถาปัตยกรรม | รูปแบบไฟล์ | ชื่อในหน้า Release |
| :---: | :--- | :---: | :---: | :--- |
| 1 | **Linux** | `x86_64`, `arm64` | AppImage | `qBittorrent Evolution For Linux (x86_64) AppImage`<br>`qBittorrent Evolution For Linux (arm64) AppImage` |
| 2 | **MacOS** | `arm64` | DMG | `qBittorrent Evolution For MacOS (arm64) DMG` |
| 3 | **Windows** | `x64`, `arm64` | Installer / Portable | `qBittorrent Evolution For Windows (x64) Installer`<br>`qBittorrent Evolution For Windows (x64) Portable`<br>`qBittorrent Evolution For Windows (arm64) Installer`<br>`qBittorrent Evolution For Windows (arm64) Portable` |

## ดาวน์โหลด

ดาวน์โหลดเวอร์ชันล่าสุดได้ที่หน้า **[GitHub Releases](https://github.com/Playragnarok/qBittorrent/releases/latest)**

> ทุก Release มาพร้อมไฟล์ `SHA256SUMS.txt` สำหรับตรวจสอบความถูกต้องของไฟล์ดาวน์โหลด

## การติดตั้งและคอมไพล์จากซอร์สโค้ด

ดูขั้นตอนการ Build และ Dependencies เพิ่มเติมได้ในไฟล์ [INSTALL](INSTALL)

## เครดิตและสัญญาอนุญาต

- เผยแพร่ภายใต้สัญญาอนุญาตตามไฟล์ [COPYING](COPYING)
- พัฒนาต่อยอดจากโปรเจกต์ [qBittorrent](https://www.qbittorrent.org) และใช้ [libtorrent](https://libtorrent.org/) โดย Arvid Norberg
- ใช้ฐานข้อมูล [IP to Country Lite](https://db-ip.com/db/download/ip-to-country-lite) จาก [DB-IP](https://db-ip.com/) ภายใต้สัญญาอนุญาต [Creative Commons Attribution 4.0 International License](https://creativecommons.org/licenses/by/4.0/)
