<p align="center"><img src="docs/assets/banner.svg" alt="Keychain Buddy: gantungan kunci pintar dengan mata animasi, ESP32-C3 SuperMini dan satu sensor sentuh" width="100%"></p>

# Keychain Buddy

Gantungan kunci pintar berbasis ESP32-C3 SuperMini. Satu sensor sentuh menjadi satu-satunya input: dengan ketukan dan tahan, pengguna membuka menu, jam, pengatur waktu fokus, stopwatch, cuaca, dan permainan. Di layar OLED, sepasang mata animasi bereaksi terhadap sentuhan, goyangan, kemiringan, dan jatuh bebas.

<p align="center"><a href="firmware/KeychainBuddy">Firmware</a> · <a href="hardware/casing">Casing</a> · <a href="docs/assets/skematik.svg">Skematik</a> · <a href="LICENSE">Lisensi</a></p>

## Ringkasan

Keychain Buddy dirancang sekecil mungkin dari sisi antarmuka: tidak ada tombol, hanya satu sensor sentuh TTP223. Semua fungsi dicapai lewat pola ketukan.

- **Satu input.** Ketuk 1 sampai 4 kali atau tahan. Arti gestur bergantung pada state: idle, menu, mode, atau portal WiFi.
- **Mata yang hidup.** Animasi RoboEyes di OLED SSD1306 128x64 bereaksi terhadap sentuhan, goyangan, jatuh bebas, dan kemiringan perangkat, lengkap dengan nada dari buzzer pasif.
- **Lima mode.** Digital Clock, Focus Timer, Stopwatch, Weather, dan Dino Runner.
- **Hemat daya.** WiFi hanya menyala saat dibutuhkan, CPU berjalan 80 MHz, dan layar mati saat perangkat menghadap ke bawah.
- **Casing cetak 3D.** Dua bagian (base dan tutup) dengan telinga kelinci, jendela OLED, lubang buzzer, dan lubang gantungan.

## Tim

Kelompok ini terdiri dari empat anggota, diurutkan sesuai abjad nama.

| No | Nama |
|---|---|
| 1 | Aaisyah Aura Wijaya Kusuma |
| 2 | Fairuz Zata Amani |
| 3 | Muhammad Arfa Aflahdani |
| 4 | Nurul Rizki Bayyinah |

## Perangkat keras

Semua modul tersambung ke ESP32-C3 SuperMini. OLED dan MPU6050 berbagi satu bus I2C.

| Komponen | Pin ESP32-C3 SuperMini |
|---|---|
| OLED SSD1306 dan MPU6050 (I2C, SCL) | GPIO5 |
| OLED SSD1306 dan MPU6050 (I2C, SDA) | GPIO6 |
| TTP223 (I/O) | GPIO10 |
| MPU6050 INT | GPIO3 (belum dipakai firmware) |
| Buzzer pasif (+) | GPIO4 |
| MPU6050 AD0 | GND (alamat 0x68) |

Catu daya berasal dari baterai LiPo 3,7 V 1200 mAh, modul pengisi TP4056 USB-C, dan sakelar geser. Keluaran sakelar masuk ke pin 5V ESP32-C3 dan VCC MPU6050. OLED dan TTP223 memakai 3V3.

<p align="center"><img src="docs/assets/skematik.svg" alt="Skematik pengkabelan Keychain Buddy: koneksi pin OLED, MPU6050, TTP223, buzzer, dan catu daya ke ESP32-C3 SuperMini" width="100%"></p>

## Casing

Casing dirancang di Fusion 360 dan dicetak dalam dua bagian. Berkas sumber dan STL siap cetak ada di folder `hardware/casing`.

| Bagian | Ukuran STL (mm) | Berkas |
|---|---|---|
| Base | 95,5 x 92,0 x 20,0 | `hardware/casing/stl/base.stl` |
| Tutup | 88,0 x 116,0 x 8,0 | `hardware/casing/stl/lid.stl` |
| Model sumber | Fusion 360 | `hardware/casing/keychain-buddy-casing.f3d` |

<p align="center"><img src="docs/assets/casing/tutup-depan.png" alt="Tutup casing tampak depan: telinga kelinci, jendela OLED, lubang buzzer, dan empat lubang sekrup" width="49%"> <img src="docs/assets/casing/base-dalam.png" alt="Base casing tampak dalam: dudukan sekrup dan penanda tata letak komponen" width="49%"></p>

## Memulai

Firmware dikompilasi dan diunggah dari Arduino IDE.

1. Pasang Arduino IDE dan paket board **esp32** dari Espressif.
2. Pilih board **ESP32C3 Dev Module** dan atur **USB CDC On Boot** ke Enabled.
3. Pasang library: Adafruit GFX Library, Adafruit SSD1306, FluxGarage RoboEyes, dan WiFiManager (tzapu).
4. Buka folder `firmware/KeychainBuddy`, lalu unggah sketch ke board.

## Gestur

Gestur dibaca dari satu sensor sentuh. Angka menunjukkan jumlah ketukan beruntun, dan Tahan berarti sentuhan panjang.

| State | 1 ketukan | 2 ketukan | 3 ketukan | 4 ketukan | Tahan |
|---|---|---|---|---|---|
| IDLE | mata tertawa | mata bingung | buka MENU | portal WiFi | mata senang |
| MENU | item berikutnya | kembali ke IDLE | kembali ke IDLE | kembali ke IDLE | jalankan mode |
| Portal WiFi | | batal | batal | batal | batal |

Layar menghadap ke bawah selama 1 detik: layar mati (mode tidur). Layar menghadap ke atas atau disentuh: bangun.

## Mode

Setiap mode dibuka dari MENU dengan menahan sensor, dan ditahan lagi untuk kembali ke MENU.

| Mode | 1 ketukan | 2 ketukan | 3 ketukan atau lebih | Tahan |
|---|---|---|---|---|
| Digital Clock | sinkron ulang NTP | | | kembali ke MENU |
| Focus Timer | mulai atau jeda | ganti durasi (5, 15, 25, 45 menit) | | kembali ke MENU |
| Stopwatch | mulai atau jeda | lap | reset | kembali ke MENU |
| Weather | segarkan | | | kembali ke MENU |
| Dino Runner | lompat (saat ditekan) | | | kembali ke MENU |

## Kalibrasi

Semua konstanta ada di `firmware/KeychainBuddy/Config.h`.

- `FLIP_DISPLAY`: putar tampilan 180 derajat. Ubah ke `false` jika layar sudah tegak.
- `TILT_X_SIGN`, `TILT_Y_SIGN`: balik arah mata saat perangkat dimiringkan.
- `Z_SIGN`: ubah ke `-1` jika mode tidur aktif saat layar menghadap ke atas.
- `WX_LAT`, `WX_LON`: koordinat lokasi cuaca (bawaan Malang).
- `HOLD_MS`, `MULTI_MS`, `SHAKE_G`, `FREEFALL_G`, `TILT_DEG`: ambang gestur dan gerak.

## Struktur firmware

Sketch dipecah per tanggung jawab. Arduino IDE menggabungkan semua berkas `.ino` dalam satu folder menjadi satu program.

| Berkas | Tanggung jawab |
|---|---|
| `KeychainBuddy.ino` | `setup`, `loop`, mesin state (idle, menu, mode, portal), tidur, dan reaksi mata |
| `Config.h` | pin, ambang gestur dan gerak, koordinat cuaca, tipe data, dan melodi buzzer |
| `Input.ino` | pembacaan sensor sentuh (ketukan, tahan, debounce) dan buzzer |
| `Motion.ino` | MPU6050: goyangan, jatuh bebas, menghadap bawah, dan kemiringan |
| `Modes.ino` | menu, kelima mode, dan semua gambar layar |
| `Network.ino` | WiFi, sinkronisasi waktu NTP, data cuaca Open-Meteo, dan portal pengaturan WiFi |

## Struktur repositori

Teks dokumentasi ditulis di `docs/src`. README di akar dibuat otomatis dari sana.

| Folder | Isi |
|---|---|
| `firmware/KeychainBuddy` | sketch Arduino untuk ESP32-C3 |
| `hardware/casing` | model Fusion 360 dan STL siap cetak |
| `docs/src` | sumber teks README |
| `docs/assets` | banner, skematik, foto casing, dan gambar hasil render |
| `brand` | font dan skrip merek dokumentasi |

## Catatan

- WiFi hanya menyala di mode Digital Clock, Weather, dan portal. Di luar itu WiFi mati dan CPU berjalan 80 MHz.
- Kredensial WiFi diatur lewat portal (4 ketukan saat idle): sambungkan ke jaringan `KeychainBuddy`, lalu buka `192.168.4.1`.
- Skor tertinggi Dino Runner disimpan di memori flash (Preferences).
- Waktu memakai zona WIB (`WIB-7`) dari `pool.ntp.org` dan `time.google.com`. Cuaca diambil dari API publik Open-Meteo.
- Permintaan cuaca memakai HTTPS tanpa verifikasi sertifikat (`setInsecure`). Ini cukup untuk data publik non-sensitif, tetapi bukan praktik yang tepat untuk data pribadi.
- Pin INT milik MPU6050 sudah tersambung ke GPIO3 tetapi belum dipakai firmware.

## Lisensi

Kode dan dokumentasi dirilis dengan lisensi MIT, atas nama para anggota kelompok. Font Instrument Sans dan JetBrains Mono di folder `brand/fonts` berlisensi SIL Open Font License 1.1, dengan teks lisensi di folder yang sama.
