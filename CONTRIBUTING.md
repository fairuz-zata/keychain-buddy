# Berkontribusi

## Firmware

Kode ada di `firmware/SmartFocusCompanion`. Semua konstanta yang bisa diubah (pin, ambang gestur, koordinat cuaca) ada di bagian atas `SmartFocusCompanion.ino`. Uji perubahan di perangkat nyata, karena perilaku gestur dan gerak bergantung pada sensor.

## Dokumentasi

`README.md` di akar dibuat otomatis. Jangan mengeditnya langsung.

1. Ubah teks di `docs/src/README.md`.
2. Pasang dependensi sekali saja: `pip install fonttools brotli`.
3. Render ulang dari akar repositori: `python docs/render.py --config readme.brand.json`.
4. Commit `docs/src`, `README.md`, dan `docs/assets/md` bersama-sama.

Gambar yang dibuat manual (`docs/assets/banner.svg`) memakai font merek. Setelah mengubahnya, jalankan `python brand/embed_fonts.py --config readme.brand.json docs/assets/banner.svg` agar font ikut tertanam.
