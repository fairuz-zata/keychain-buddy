<p align="center"><img src="docs/assets/banner.svg" alt="Smart Focus Companion: pendamping fokus dengan mata animasi, ESP32-C3 SuperMini dan satu sensor sentuh" width="100%"></p>

# Smart Focus Companion

Pendamping fokus belajar berbasis ESP32-C3 SuperMini, berbentuk kotak bertelinga kelinci 10 x 8 x 12 cm yang bisa digantung. Satu sensor sentuh menjadi satu-satunya input: dengan ketukan dan tahan, pengguna membuka menu, jam, pengatur waktu fokus, stopwatch, cuaca, permainan, dan statistik. Di layar OLED, sepasang mata animasi bereaksi terhadap sentuhan, goyangan, kemiringan, dan jatuh bebas.

<p align="center"><a href="firmware/SmartFocusCompanion">Firmware</a> · <a href="hardware/casing">Casing</a> · <a href="docs/assets/skematik.png">Skematik</a> · <a href="LICENSE">Lisensi</a></p>

## Ringkasan

Smart Focus Companion dirancang sekecil mungkin dari sisi antarmuka: tidak ada tombol, hanya satu sensor sentuh TTP223. Semua fungsi dicapai lewat pola ketukan.

- **Satu input.** Ketuk 1 atau 2 kali, atau tahan. Arti gestur bergantung pada state: idle, menu, mode, atau portal WiFi.
- **Mata yang hidup.** Animasi RoboEyes di OLED SSD1306 128x64 bereaksi terhadap sentuhan, goyangan, jatuh bebas, dan kemiringan perangkat, lengkap dengan nada dari buzzer pasif.
- **Tujuh item menu.** Digital Clock, Focus Timer, Stopwatch, Weather, Dino Game, WiFi Setup, dan Statistik.
- **Pengatur fokus.** Pilihan 15, 25, 45, atau 60 menit, pesan semangat saat sisa 15 dan 5 menit, deteksi gangguan saat perangkat diangkat, serta streak sesi yang disimpan di memori flash.
- **Hemat daya.** WiFi hanya menyala saat dibutuhkan, CPU berjalan 80 MHz saat sesi fokus dan layar mati, dan layar mati sendiri setelah diam.
- **Casing cetak 3D tanpa baut.** Badan dan tutup bawah dikunci dengan empat klip snap-fit.

## Tim

Kelompok ini terdiri dari lima anggota, diurutkan sesuai abjad nama.

| No | Nama |
|---|---|
| 1 | Aaisyah Aura Wijaya Kusuma |
| 2 | Fairuz Zata Amani |
| 3 | Muhammad Arfa Aflahdani |
| 4 | Nurul Rizki Bayyinah |
| 5 | Raden M. Mushlih Arrafi |

## Perangkat keras

Semua modul tersambung ke ESP32-C3 SuperMini. OLED dan MPU6050 berbagi satu bus I2C.

| Komponen | Pin ESP32-C3 SuperMini |
|---|---|
| OLED SSD1306 dan MPU6050 (I2C, SCL) | GPIO5 |
| OLED SSD1306 dan MPU6050 (I2C, SDA) | GPIO6 |
| TTP223 (I/O) | GPIO10 |
| MPU6050 INT (data-ready) | GPIO3 |
| Buzzer pasif (+) | GPIO4 |
| MPU6050 AD0 | GND (alamat 0x68) |

Perangkat tidak memakai baterai. Daya masuk lewat port USB-C ESP32-C3 SuperMini dari adaptor 5 V atau port USB komputer. Pin 5V ESP32-C3 memberi daya ke VCC MPU6050, sedangkan OLED dan TTP223 memakai 3V3. Pemantauan tegangan USB lewat pembagi tegangan di GPIO1 tersedia di firmware tetapi nonaktif secara bawaan (`VBUS_MON_ENABLED = false`).

ESP32-C3 SuperMini ditancapkan ke breadboard mini 300 titik (83 x 37 x 7 mm), jadi rangkaian bisa dirakit tanpa solder. Tumpukan breadboard dan ESP32 setinggi sekitar 15 mm.

<p align="center"><img src="docs/assets/skematik.png" alt="Skematik pengkabelan Smart Focus Companion: koneksi pin OLED, MPU6050, TTP223, buzzer, dan catu daya ke ESP32-C3 SuperMini" width="100%"></p>

## Casing

Casing dirancang di Fusion 360 dan dicetak dalam dua bagian: badan (muka depan, samping, belakang, atas, dan telinga) serta tutup bawah. Keduanya dikunci dengan empat klip snap-fit, tanpa baut dan tanpa lem. Berkas sumber dan STL siap cetak ada di folder `hardware/casing`.

| Bagian | Ukuran STL (mm) | Berkas |
|---|---|---|
| Badan | 107,5 x 80,6 x 129,0 | `hardware/casing/stl/body.stl` |
| Tutup bawah | 100,0 x 80,0 x 25,0 | `hardware/casing/stl/cap.stl` |
| Model sumber | Fusion 360 | `hardware/casing/smart-focus-companion-casing.f3d` |

Kotak terpasang berukuran 100 x 80 x 120 mm (lebar, tebal, tinggi) dengan dinding 2 mm. Dengan telinga, lug gantungan, dan cincin TOUCH, ukuran luarnya sekitar 107,5 x 80,6 x 144 mm.

| Bagian | Ukuran dan posisi |
|---|---|
| Cekungan OLED | 28,5 x 29,0 mm, dalam 4 mm, di bagian atas muka depan. Layar duduk rata dengan permukaan, celah 0,6 mm per sisi |
| Lubang pin OLED | 12 x 3,6 mm di tepi atas cekungan |
| Sensor sentuh | TTP223 duduk di sisi dalam muka depan, dinding depan tersisa 1 mm. Cincin TOUCH timbul Ø16 mm menandai tempat menyentuh |
| Lubang buzzer | 7 lubang Ø2 mm di kiri bawah muka depan |
| Lubang USB | 10 x 5 mm, pusat 15 mm dari dasar: dinding kiri untuk USB-C ESP32-C3. Lubang USB di dinding kanan tidak dipakai (sisa rancangan berbaterai) |
| Lubang saklar | 23 x 17 mm di dinding kanan bagian atas, tidak dipakai (sisa rancangan berbaterai) |
| Klip snap-fit | 4 buah, dua di tiap sisi. Lepas dengan menekan tonjolan klip lewat jendela di dinding samping |
| Lug gantungan | cincin Ø9 mm dengan lubang Ø4 mm di sisi kiri |

Tidak ada sekat atau dudukan di dalam. Buzzer dan breadboard ditempel ke lantai tutup bawah dengan double tape atau lem.

<p align="center"><img src="docs/assets/casing/depan-kanan.png" alt="Casing tampak depan dan kanan: telinga, cekungan OLED, cincin TOUCH, lubang buzzer, dan lubang cadangan" width="32%"> <img src="docs/assets/casing/belakang-kanan.png" alt="Casing tampak belakang dan kanan: lubang USB kanan dan lubang saklar (tidak dipakai), dan klip snap-fit" width="32%"> <img src="docs/assets/casing/belakang-kiri.png" alt="Casing tampak belakang dan kiri: lubang USB ESP32-C3 dan lug gantungan" width="32%"></p>

Saran cetak:

- Tutup bawah dicetak dengan lantai di bed, tanpa support.
- Badan dicetak berdiri dengan bagian terbuka di bed, dengan support untuk langit-langit dan lug gantungan.
- Bahan PETG lebih awet untuk klip yang sering dibuka.
- Kelonggaran klip dan dinding sentuh 1 mm bergantung pada printer. Cetak uji dulu, lalu sesuaikan parameter di berkas Fusion.

## Merakit

1. Tancapkan ESP32-C3 SuperMini ke breadboard, lalu sambungkan modul sesuai skematik.
2. Tempel buzzer dan breadboard ke lantai tutup bawah. Sejajarkan port USB ESP32-C3 dengan lubang di dinding kiri.
3. Pasang MPU6050 berdiri sejajar muka depan.
4. Masukkan layar OLED dari depan ke cekungannya sampai rata. Sambungkan 4 pinnya lewat lubang pin ke ESP32-C3.
5. Tempel TTP223 di sisi dalam muka depan, tepat di belakang cincin TOUCH, dan sambungkan ke GPIO10.
6. Dorong badan ke tutup bawah sampai keempat klip berbunyi klik.

## Memulai

Firmware dikompilasi dan diunggah dari Arduino IDE.

1. Pasang Arduino IDE dan paket board **esp32** dari Espressif.
2. Pilih board **ESP32C3 Dev Module** dan atur **USB CDC On Boot** ke Enabled.
3. Pasang library: Adafruit GFX Library, Adafruit SSD1306, FluxGarage RoboEyes, dan WiFiManager (tzapu). MPU6050 dibaca langsung lewat register I2C, jadi tidak perlu library tambahan.
4. Buka folder `firmware/SmartFocusCompanion`, lalu unggah sketch ke board.

## Gestur

Gestur dibaca dari satu sensor sentuh. Angka menunjukkan jumlah ketukan beruntun, dan Tahan berarti sentuhan panjang (600 ms). Ketukan ke-3 atau lebih tidak dipakai.

| State | 1 ketukan | 2 ketukan | Tahan |
|---|---|---|---|
| IDLE | buka MENU | mata berkedip | mata senang (dielus) |
| MENU | item berikutnya | pilih dan buka item | kembali ke IDLE |
| Portal WiFi | | | keluar (setelah 2 detik) |

Menu berisi Digital Clock, Focus Timer, Stopwatch, Weather, Dino Game, WiFi Setup, dan Statistik. Layar mati sendiri setelah diam: 3 menit di mode mata dan 1 menit di layar lain yang pasif. Mata mulai mengantuk setelah 1 menit tanpa aktivitas. Sentuhan atau gerakan membangunkan layar.

## Mode

Setiap mode dibuka dari MENU dengan 2 ketukan.

| Mode | 1 ketukan | 2 ketukan | Tahan |
|---|---|---|---|
| Digital Clock | | keluar ke IDLE | kembali ke MENU |
| Focus Timer (pilih durasi) | ganti durasi (15, 25, 45, 60 menit) | keluar ke IDLE | mulai sesi |
| Focus Timer (berjalan) | | diabaikan | tahan 2 detik: batalkan sesi |
| Focus Timer (selesai) | kembali ke MENU | keluar ke IDLE | keluar ke IDLE |
| Stopwatch | lap (saat jalan) atau reset (saat berhenti) | keluar ke IDLE | mulai atau berhenti |
| Weather | | keluar ke IDLE | kembali ke MENU |
| Dino Game | sentuh untuk lompat. Saat game over: main lagi | saat game over: kembali ke MENU | saat game over: kembali ke MENU |
| Statistik | | keluar ke IDLE | kembali ke MENU |

Saat sesi fokus berjalan, mengangkat atau menggoyang perangkat tercatat sebagai gangguan dan memunculkan peringatan di layar.

## Kalibrasi

Semua konstanta ada di bagian atas `firmware/SmartFocusCompanion/SmartFocusCompanion.ino`.

- `TILT_X_SIGN`, `TILT_Y_SIGN`: balik arah mata saat perangkat dimiringkan. MPU6050 dipasang berdiri sejajar muka depan.
- `TILT_THRESH`, `SHAKE_THRESH`, `SHAKE_HITS_NEEDED`, `FREEFALL_THRESH`, `LIFT_THRESH`: ambang kemiringan, goyangan, jatuh bebas, dan gangguan saat fokus.
- `TOUCH_PROFILE`: 0 normal, 1 peka (sentuhan lemah), 2 tahan noise (sering terpicu sendiri). `TOUCH_DEBUG` mencetak perubahan level pin sentuh.
- `HOLD_MS`, `TAP_TIMEOUT`, `CANCEL_HOLD_MS`: waktu tahan, jeda antar ketukan, dan tahan pembatalan sesi fokus.
- `BUZZER_PASSIVE`, `BUZZER_ACTIVE_LOW`: jenis buzzer.
- `CITY_NAME`, `WEATHER_LAT`, `WEATHER_LON`: lokasi cuaca (bawaan Malang).
- `EYES_OFF_MS`, `PASSIVE_OFF_MS`, `EYES_DROWSY_MS`: waktu layar mati dan mata mengantuk.
- `WIFI_TX_POWER`: daya pancar WiFi. Naikkan jika hotspot atau portal tidak terlihat.
- `DEMO_MODE`: durasi fokus dipersingkat menjadi detik untuk pengujian.

## Struktur firmware

Seluruh program ada dalam satu sketch dan dibagi per tanggung jawab.

| Bagian | Tanggung jawab |
|---|---|
| `setup`, `loop` | inisialisasi, pengawas (watchdog) 20 detik, dan mesin state non-blocking |
| Sentuhan | interupsi tepi TTP223, debounce, ketukan, tahan, dan profil kepekaan |
| Gerak | MPU6050 lewat register I2C, sampling 50 Hz dari pin INT, goyangan, jatuh bebas, kemiringan, dan gangguan fokus |
| Tampilan | animasi RoboEyes, menu, jam, fokus, stopwatch, cuaca, statistik, dan Dino Game |
| Jaringan | WiFi, sinkronisasi waktu NTP, data cuaca Open-Meteo, dan portal pengaturan WiFi |
| Buzzer | urutan nada non-blocking untuk umpan balik dan alarm fokus |
| Penyimpanan | statistik fokus dan skor Dino Game di memori flash (Preferences) |

## Struktur repositori

Teks dokumentasi ditulis di `docs/src`. README di akar dibuat otomatis dari sana.

| Folder | Isi |
|---|---|
| `firmware/SmartFocusCompanion` | sketch Arduino untuk ESP32-C3 |
| `hardware/casing` | model Fusion 360 dan STL siap cetak |
| `docs/src` | sumber teks README |
| `docs/assets` | banner, skematik, render casing, dan gambar hasil render |
| `docs/ilustrasi` | ilustrasi interaktif perilaku perangkat (buka berkas HTML di browser) |
| `brand` | font dan skrip merek dokumentasi |

## Catatan

- WiFi hanya menyala di mode Digital Clock, Weather, dan portal. Di luar itu WiFi mati.
- Kredensial WiFi diatur lewat Menu, pilih WiFi Setup: sambungkan ke jaringan `RoboEyes-Setup`, lalu buka `192.168.4.1`.
- Statistik fokus (selesai, gagal, total waktu, gangguan, streak, dan streak terbaik) serta skor tertinggi Dino Game disimpan di memori flash (Preferences).
- Waktu memakai zona WIB (GMT+7) dari `pool.ntp.org`, `time.google.com`, dan `time.nist.gov`. Cuaca diambil dari API publik Open-Meteo.
- Permintaan cuaca memakai HTTPS tanpa verifikasi sertifikat (`setInsecure`). Ini cukup untuk data publik non-sensitif, tetapi bukan praktik yang tepat untuk data pribadi.
- Pin INT milik MPU6050 dipakai sebagai interupsi data-ready di GPIO3. Jika interupsi tidak terdeteksi, firmware memakai timer 50 Hz.
- Firmware tidak lagi mematikan layar berdasarkan posisi menghadap bawah. Layar mati berdasarkan waktu diam.

## Lisensi

Kode dan dokumentasi dirilis dengan lisensi MIT, atas nama para anggota kelompok. Font Instrument Sans dan JetBrains Mono di folder `brand/fonts` berlisensi SIL Open Font License 1.1, dengan teks lisensi di folder yang sama.
